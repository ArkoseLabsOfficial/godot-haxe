/**************************************************************************/
/*  haxe_export_plugin.cpp                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "haxe_export_plugin.h"

#include "../haxe_abi.h"
#include "../haxe_build.h"
#include "../haxe_project.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/zip_io.h"
#include "core/os/os.h"
#include "core/string/translation.h"
#include "core/version.h"
#include "editor/editor_node.h"
#include "editor/export/editor_export_platform.h"
#include "editor/export/editor_export_preset.h"
#include "editor/export/export_template_manager.h"
#include "editor/file_system/editor_paths.h"
#include "editor/settings/editor_settings.h"

#include <cstring>

/* Export-preset keys of the Haxe section. They are read back in
 * `_export_begin()` and turned into `HaxeBuild::Options`. */
static const char *const HAXE_OPTION_DCE = "haxe/dce";
static const char *const HAXE_OPTION_DEFINES = "haxe/defines";
static const char *const HAXE_OPTION_ARGUMENTS = "haxe/extra_arguments";

namespace {

/* Reads a preset option that should be a list of strings. The editor stores a
 * `PackedStringArray`, but a hand-edited preset file can hold an `Array` or a
 * single comma-separated `String`; all three mean the same thing. */
Vector<String> haxe_preset_string_list(const Variant &p_value) {
	Vector<String> result;
	switch (p_value.get_type()) {
		case Variant::PACKED_STRING_ARRAY: {
			for (const String &item : PackedStringArray(p_value)) {
				result.push_back(item);
			}
		} break;
		case Variant::ARRAY: {
			for (const Variant &item : Array(p_value)) {
				result.push_back(String(item));
			}
		} break;
		case Variant::STRING: {
			for (const String &item : String(p_value).split(",")) {
				result.push_back(item);
			}
		} break;
		default:
			break;
	}
	return result;
}

/* The compiler configuration this preset asks for, layered on the project
 * settings by `HaxeBuild::Options`. An index of 0 means "leave it to the
 * project", so a preset that never touched the section is a pure pass-through. */
HaxeBuild::Options haxe_options_from_preset(const Ref<EditorExportPreset> &p_preset) {
	HaxeBuild::Options options;
	if (p_preset.is_null()) {
		return options;
	}
	// 0 = project default, 1 = full, 2 = std, 3 = no (see
	// `_get_export_options`).
	if (p_preset->has(HAXE_OPTION_DCE)) {
		switch ((int)p_preset->get(HAXE_OPTION_DCE)) {
			case 1:
				options.dce = "full";
				break;
			case 2:
				options.dce = "std";
				break;
			case 3:
				options.dce = "no";
				break;
			default:
				break;
		}
	}
	if (p_preset->has(HAXE_OPTION_DEFINES)) {
		for (const String &define : haxe_preset_string_list(p_preset->get(HAXE_OPTION_DEFINES))) {
			options.defines.push_back(define);
		}
	}
	if (p_preset->has(HAXE_OPTION_ARGUMENTS)) {
		for (const String &argument : haxe_preset_string_list(p_preset->get(HAXE_OPTION_ARGUMENTS))) {
			options.arguments.push_back(argument);
		}
	}
	return options;
}

} // namespace

namespace {

/* Any binary built with this module registers the `HaxeScript` class, so the
 * class name is present in its read-only data. Official export templates ship
 * no Haxe module, so searching an export template for this string tells a
 * Haxe-enabled template apart from one that would fail at runtime with a
 * confusing "no loader found for resource" error. */
const char *const HAXE_TEMPLATE_MARKER = "HaxeScript";

/* The ABIs Godot's Android exporter can package, in the order it reports
 * them. The names are also the hxcpp target that produces each library. */
const char *const ANDROID_ABIS[] = { "armeabi-v7a", "arm64-v8a", "x86", "x86_64" };

/* Keeps an editor progress entry alive for as long as the Haxe library is
 * compiled. The build shells out to `haxe`, hxcpp and the platform compilers
 * with no progress reporting of its own, so without this the export looks
 * frozen for however long the compile takes (the editor's progress dialog in
 * the GUI, `[ 42% ] ...` lines on a `--headless --export-*` command line). */
struct HaxeBuildProgress {
	EditorProgress *progress = nullptr;

	HaxeBuildProgress(const String &p_label, int p_amount) {
		progress = memnew(EditorProgress("haxe_export", p_label, p_amount));
	}

	~HaxeBuildProgress() {
		memdelete(progress);
	}

	void step(const String &p_state, int p_index) {
		progress->step(p_state, p_index);
	}
};

/* Resolves the Android NDK the Haxe cross-build uses. The hint each variable
 * carries can be the NDK, a directory of versioned NDKs, or an SDK, and a
 * working install is always preferred over a value that only shadows it:
 * `HaxeBuild::find_android_ndk()` knows every layout, so this only decides
 * which hints to try and in what order. `ANDROID_NDK_ROOT`/`ANDROID_NDK_DIR`
 * name the NDK directly; `ANDROID_SDK` is not a variable the Android tools
 * set, while `ANDROID_HOME` and `ANDROID_SDK_ROOT` are, and Godot's own
 * Android exporter defaults `android_sdk_path` from `ANDROID_HOME`. The
 * EditorSettings value is the last fallback. */
String find_android_ndk_root() {
	for (const char *variable : { "ANDROID_NDK_ROOT", "ANDROID_NDK_DIR", "ANDROID_HOME", "ANDROID_SDK_ROOT", "ANDROID_SDK" }) {
		const String value = OS::get_singleton()->get_environment(variable).strip_edges();
		if (value.is_empty()) {
			continue;
		}
		const String ndk = HaxeBuild::find_android_ndk(value);
		if (!ndk.is_empty()) {
			return ndk;
		}
	}
	const String configured = String(EDITOR_GET("export/android/android_sdk_path")).strip_edges();
	if (!configured.is_empty()) {
		return HaxeBuild::find_android_ndk(configured);
	}
	return String();
}

/* The installed export template with this name, or an empty string.
 * `EditorExportPlatform::find_export_template` is protected, and it only joins
 * the templates directory, the engine version and the file name. */
String find_installed_template(const String &p_name) {
	EditorPaths *paths = EditorPaths::get_singleton();
	if (paths == nullptr) {
		return String();
	}
	const String path = paths->get_export_templates_dir().path_join(GODOT_VERSION_FULL_CONFIG).path_join(p_name);
	return FileAccess::exists(path) ? path : String();
}

/* Whether `p_needle` occurs in a file or, when `p_path` is a directory, in any
 * file below it. Android puts its engine library inside an APK or an AAR from
 * the Gradle build template, so the marker can be one archive level down. */
bool path_contains_marker(const String &p_path, const char *p_needle, int p_depth = 0);

/* Whether `p_bytes` starts with the magic number of a compiled binary: an ELF
 * shared library or executable, a Mach-O image (thin or universal), an `ar`
 * static library (the iOS template ships `libgodot.a`), a Windows PE image, or
 * a WebAssembly module. The template archives name their engine library
 * differently — `libgodot_android.so`, `godot.wasm`, the macOS bundle's
 * extensionless executable, `libgodot.a` — so the entry is matched by content
 * rather than by file name. */
bool looks_like_binary(const uint8_t *p_bytes) {
	// ELF.
	if (p_bytes[0] == 0x7F && p_bytes[1] == 'E' && p_bytes[2] == 'L' && p_bytes[3] == 'F') {
		return true;
	}
	// Mach-O thin (32/64-bit, both endiannesses) and universal ("fat").
	if (p_bytes[0] == 0xFE && p_bytes[1] == 0xED && p_bytes[2] == 0xFA && (p_bytes[3] == 0xCE || p_bytes[3] == 0xCF)) {
		return true;
	}
	if ((p_bytes[0] == 0xCE || p_bytes[0] == 0xCF) && p_bytes[1] == 0xFA && p_bytes[2] == 0xED && p_bytes[3] == 0xFE) {
		return true;
	}
	if (p_bytes[0] == 0xCA && p_bytes[1] == 0xFE && p_bytes[2] == 0xBA && p_bytes[3] == 0xBE) {
		return true;
	}
	if (p_bytes[0] == 0xBE && p_bytes[1] == 0xBA && p_bytes[2] == 0xFE && p_bytes[3] == 0xCA) {
		return true;
	}
	// `ar` static library.
	if (p_bytes[0] == '!' && p_bytes[1] == '<' && p_bytes[2] == 'a' && p_bytes[3] == 'r') {
		return true;
	}
	// Windows PE.
	if (p_bytes[0] == 'M' && p_bytes[1] == 'Z') {
		return true;
	}
	// WebAssembly.
	if (p_bytes[0] == 0x00 && p_bytes[1] == 'a' && p_bytes[2] == 's' && p_bytes[3] == 'm') {
		return true;
	}
	return false;
}

/* Whether an APK/AAR/web template contains a native library or WebAssembly
 * module carrying `p_needle`. Godot's Android templates store their libraries
 * compressed (`useLegacyPackaging` is on for the minimum SDK Godot targets) and
 * a web template is a zip, so the marker is never visible in the archive bytes:
 * every binary entry has to be inflated and searched. */
bool archive_contains_marker(const String &p_path, const char *p_needle) {
	const int needle_length = (int)strlen(p_needle);
	if (needle_length == 0) {
		return true;
	}
	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	unzFile package = unzOpen2(p_path.utf8().get_data(), &io);
	if (package == nullptr) {
		return false;
	}

	const int chunk_size = 1 << 20;
	Vector<uint8_t> buffer;
	buffer.resize(chunk_size + needle_length);
	bool found = false;
	for (int ret = unzGoToFirstFile(package); ret == UNZ_OK && !found; ret = unzGoToNextFile(package)) {
		unz_file_info64 info;
		String entry;
		if (godot_unzip_get_current_file_info(package, info, entry) != UNZ_OK) {
			continue;
		}
		if (unzOpenCurrentFile(package) != UNZ_OK) {
			continue;
		}
		int carry = 0;
		bool first_chunk = true;
		while (true) {
			const int read = unzReadCurrentFile(package, buffer.ptrw() + carry, chunk_size);
			if (read <= 0) {
				break;
			}
			const int total = carry + read;
			if (first_chunk) {
				first_chunk = false;
				// Only a compiled binary can carry the marker; the archive
				// also holds assets and text files that would otherwise be
				// searched for nothing.
				if (total < 4 || !looks_like_binary(buffer.ptr())) {
					break;
				}
			}
			for (int i = 0; i + needle_length <= total; i++) {
				if (memcmp(buffer.ptr() + i, p_needle, needle_length) == 0) {
					found = true;
					break;
				}
			}
			if (found) {
				break;
			}
			carry = MIN(needle_length - 1, total);
			memmove(buffer.ptrw(), buffer.ptr() + total - carry, carry);
		}
		unzCloseCurrentFile(package);
	}
	unzClose(package);
	return found;
}

/* Reads one unsigned LEB128 integer, the encoding WebAssembly uses for counts,
 * lengths and indexes. `r_offset` is advanced past it; false means the bytes
 * ended early or the encoding is not a valid 64-bit integer. */
bool wasm_read_uleb128(const Vector<uint8_t> &p_bytes, int &r_offset, int p_end, uint64_t &r_value) {
	r_value = 0;
	int shift = 0;
	while (r_offset < p_end) {
		const uint8_t byte = p_bytes[r_offset++];
		r_value |= (uint64_t)(byte & 0x7f) << shift;
		if ((byte & 0x80) == 0) {
			return true;
		}
		shift += 7;
		if (shift > 63) {
			return false;
		}
	}
	return false;
}

/* Whether a WebAssembly module's export section lists `p_symbol`.
 *
 * Export names are length-prefixed UTF-8, not null terminated, so the module is
 * walked section by section and the export section (id 7) is read entry by
 * entry. Reading the structure is precise, unlike searching the bytes, which
 * would also match the optional debug `name` section. */
bool wasm_exports_symbol(const Vector<uint8_t> &p_bytes, const String &p_symbol) {
	if (p_bytes.size() < 8 || p_bytes[0] != 0x00 || p_bytes[1] != 0x61 || p_bytes[2] != 0x73 || p_bytes[3] != 0x6d) {
		return false;
	}
	const CharString symbol = p_symbol.utf8();
	const int size = p_bytes.size();
	int offset = 8;
	while (offset < size) {
		uint64_t section_id = 0;
		uint64_t section_size = 0;
		if (!wasm_read_uleb128(p_bytes, offset, size, section_id) || !wasm_read_uleb128(p_bytes, offset, size, section_size)) {
			return false;
		}
		const int section_end = (int)MIN((uint64_t)size, (uint64_t)offset + section_size);
		if (section_id == 7) {
			int cursor = offset;
			uint64_t count = 0;
			if (!wasm_read_uleb128(p_bytes, cursor, section_end, count)) {
				return false;
			}
			for (uint64_t i = 0; i < count; i++) {
				uint64_t name_length = 0;
				if (!wasm_read_uleb128(p_bytes, cursor, section_end, name_length) || (int)name_length > section_end - cursor) {
					return false;
				}
				if ((int)name_length == symbol.length() && memcmp(p_bytes.ptr() + cursor, symbol.get_data(), symbol.length()) == 0) {
					return true;
				}
				cursor += (int)name_length;
				// Export kind (byte) and index (uleb128), neither of which is
				// needed past skipping them to reach the next name.
				if (cursor >= section_end) {
					return false;
				}
				cursor++;
				uint64_t index = 0;
				if (!wasm_read_uleb128(p_bytes, cursor, section_end, index)) {
					return false;
				}
			}
			return false;
		}
		offset = section_end;
	}
	return false;
}

/* Whether the main runtime module of a web template exports `p_symbol`.
 *
 * The engine module lives in `godot.side.wasm`; `godot.wasm` is the small
 * runtime that exports the host's libc and C ABI to the side modules the page
 * loads. A custom template that resolves here (rather than through the installed
 * directory) is still a zip, and a template that cannot be read does not make
 * the export fail: only a definite "not exported" does. */
bool web_template_exports_symbol(const String &p_path, const String &p_symbol) {
	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	unzFile package = unzOpen2(p_path.utf8().get_data(), &io);
	if (package == nullptr) {
		return true;
	}
	bool found = false;
	bool checked = false;
	for (int ret = unzGoToFirstFile(package); ret == UNZ_OK; ret = unzGoToNextFile(package)) {
		unz_file_info64 info;
		String entry;
		if (godot_unzip_get_current_file_info(package, info, entry) != UNZ_OK || entry != "godot.wasm") {
			continue;
		}
		if (unzOpenCurrentFile(package) != UNZ_OK) {
			break;
		}
		Vector<uint8_t> bytes;
		bytes.resize((int)info.uncompressed_size);
		const int read = bytes.is_empty() ? 0 : unzReadCurrentFile(package, bytes.ptrw(), bytes.size());
		unzCloseCurrentFile(package);
		checked = read == (int)bytes.size();
		if (checked) {
			found = wasm_exports_symbol(bytes, p_symbol);
		}
		break;
	}
	unzClose(package);
	return !checked || found;
}

/* Whether a zip archive has an entry with this exact name. A web template built
 * with `dlink_enabled=yes` carries the engine as a side module; without it the
 * page has no dynamic linker to load the Haxe module. */
bool archive_has_entry(const String &p_path, const String &p_entry) {
	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	unzFile package = unzOpen2(p_path.utf8().get_data(), &io);
	if (package == nullptr) {
		return false;
	}
	bool found = false;
	for (int ret = unzGoToFirstFile(package); ret == UNZ_OK && !found; ret = unzGoToNextFile(package)) {
		unz_file_info64 info;
		String entry;
		if (godot_unzip_get_current_file_info(package, info, entry) != UNZ_OK) {
			continue;
		}
		found = entry == p_entry;
	}
	unzClose(package);
	return found;
}

bool file_contains_marker(const String &p_path, const char *p_needle) {
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
	if (file.is_null()) {
		return false;
	}
	const int needle_length = (int)strlen(p_needle);
	if (needle_length == 0) {
		return true;
	}
	// A zip-based template (APK, AAR) has to be searched entry by entry.
	if (file->get_length() >= 4) {
		uint8_t magic[4];
		if (file->get_buffer(magic, 4) == 4 && magic[0] == 'P' && magic[1] == 'K') {
			return archive_contains_marker(p_path, p_needle);
		}
		file->seek(0);
	}
	const int chunk_size = 1 << 20;
	Vector<uint8_t> buffer;
	buffer.resize(chunk_size + needle_length);
	int carry = 0;
	while (true) {
		const int read = file->get_buffer(buffer.ptrw() + carry, chunk_size);
		if (read <= 0) {
			break;
		}
		const int total = carry + read;
		for (int i = 0; i + needle_length <= total; i++) {
			if (memcmp(buffer.ptr() + i, p_needle, needle_length) == 0) {
				return true;
			}
		}
		carry = MIN(needle_length - 1, total);
		memmove(buffer.ptrw(), buffer.ptr() + total - carry, carry);
	}
	return false;
}

bool path_contains_marker(const String &p_path, const char *p_needle, int p_depth) {
	if (!DirAccess::dir_exists_absolute(p_path)) {
		return file_contains_marker(p_path, p_needle);
	}
	// The Gradle build template nests the engine archive a couple of
	// directories deep (app/libs/<target>/godot-lib.<target>.aar).
	if (p_depth > 4) {
		return false;
	}
	Ref<DirAccess> dir = DirAccess::open(p_path);
	if (dir.is_null()) {
		return false;
	}
	Vector<String> entries;
	dir->list_dir_begin();
	for (String name = dir->get_next(); !name.is_empty(); name = dir->get_next()) {
		if (name == "." || name == "..") {
			continue;
		}
		entries.push_back(p_path.path_join(name));
	}
	dir->list_dir_end();
	for (const String &entry : entries) {
		if (path_contains_marker(entry, p_needle, p_depth + 1)) {
			return true;
		}
	}
	return false;
}

/* The compiler diagnostics of a failed build, one per line. `Result::message`
 * only carries a count for a compile failure, so the errors it parsed are what
 * tells the user which file and line to fix. */
String format_build_errors(const HaxeBuild::Result &p_result) {
	return HaxeBuild::format_errors(p_result);
}

/* Checks that an export template was built for the same host API version as this
 * editor. The library this export compiles installs the editor's host API
 * version, and the template's engine refuses a library built for another one, so
 * a template from an older engine would produce a game that fails on every start
 * with "incompatible host API version". Refusing the export here turns that into
 * a message that names the cause. A Haxe template built before the marker existed
 * cannot be identified and only warns. */
bool check_template_host_abi(const Ref<EditorExportPlatform> &p_platform, const String &p_template_path, const String &p_what) {
	if (HaxeExportPlugin::template_host_abi_matches(p_template_path)) {
		return true;
	}
	if (HaxeExportPlugin::template_declares_host_abi(p_template_path)) {
		p_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
				vformat("The %s export template '%s' was built for a different host API version than this editor (%d). The compiled Haxe library and the engine that loads it have to come from the same build, so the game would fail with 'incompatible host API version'. Rebuild the export templates from this engine and select them again.",
						p_what, p_template_path, (int)HXGODOT_ABI_VERSION));
		return false;
	}
	p_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_WARNING, TTR("Haxe"),
			vformat("Could not confirm that the %s export template '%s' was built for this editor's host API version (%d). If the game reports 'incompatible host API version', rebuild the export templates from this engine.",
					p_what, p_template_path, (int)HXGODOT_ABI_VERSION));
	return true;
}

} // namespace

String HaxeExportPlugin::get_name() const {
	return "Haxe";
}

bool HaxeExportPlugin::template_contains_haxe(const String &p_path) {
	return path_contains_marker(p_path, HAXE_TEMPLATE_MARKER);
}

bool HaxeExportPlugin::template_host_abi_matches(const String &p_path) {
	return path_contains_marker(p_path, HXGODOT_TEMPLATE_ABI_MARKER);
}

bool HaxeExportPlugin::template_declares_host_abi(const String &p_path) {
	return path_contains_marker(p_path, "hxgodot-abi=");
}

int HaxeExportPlugin::web_template_threads(const String &p_path) {
	// Emscripten only emits the dlsync thread entry point in a `-pthread`
	// build, and the name is looked up as a string by the glue, so it survives
	// closure or minification. A single-threaded template has no reason to
	// mention it at all.
	const char *const marker = "_emscripten_dlsync_threads";
	const int marker_length = (int)strlen(marker);

	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	unzFile package = unzOpen2(p_path.utf8().get_data(), &io);
	if (package == nullptr) {
		return -1;
	}

	int result = -1;
	for (int ret = unzGoToFirstFile(package); ret == UNZ_OK; ret = unzGoToNextFile(package)) {
		unz_file_info64 info;
		String entry;
		if (godot_unzip_get_current_file_info(package, info, entry) != UNZ_OK || entry != "godot.js") {
			continue;
		}
		if (unzOpenCurrentFile(package) != UNZ_OK) {
			break;
		}
		const int chunk_size = 1 << 20;
		Vector<uint8_t> buffer;
		buffer.resize(chunk_size + marker_length);
		int carry = 0;
		bool found = false;
		while (true) {
			const int read = unzReadCurrentFile(package, buffer.ptrw() + carry, chunk_size);
			if (read <= 0) {
				break;
			}
			const int total = carry + read;
			for (int i = 0; i + marker_length <= total; i++) {
				if (memcmp(buffer.ptr() + i, marker, marker_length) == 0) {
					found = true;
					break;
				}
			}
			if (found) {
				break;
			}
			carry = MIN(marker_length - 1, total);
			memmove(buffer.ptrw(), buffer.ptr() + total - carry, carry);
		}
		unzCloseCurrentFile(package);
		result = found ? 1 : 0;
		break;
	}
	unzClose(package);
	return result;
}

void HaxeExportPlugin::_get_export_options(const Ref<EditorExportPlatform> &p_export_platform, List<EditorExportPlatform::ExportOption> *r_options) const {
	(void)p_export_platform;
	// A project with no Haxe source and no library class has nothing for these
	// options to affect; keeping them out of its export dialog avoids
	// advertising a compiler configuration that is never used.
	if (HaxeProject::scan_sources().is_empty() && HaxeProject::get_library_global_classes().is_empty()) {
		return;
	}

	r_options->push_back(EditorExportPlatform::ExportOption(
			PropertyInfo(Variant::INT, HAXE_OPTION_DCE, PROPERTY_HINT_ENUM,
					"Project default (see Project Settings),full,std,no"),
			0));
	r_options->push_back(EditorExportPlatform::ExportOption(
			PropertyInfo(Variant::PACKED_STRING_ARRAY, HAXE_OPTION_DEFINES, PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT),
			PackedStringArray()));
	r_options->push_back(EditorExportPlatform::ExportOption(
			PropertyInfo(Variant::PACKED_STRING_ARRAY, HAXE_OPTION_ARGUMENTS, PROPERTY_HINT_NONE, "", PROPERTY_USAGE_DEFAULT),
			PackedStringArray()));
}

String HaxeExportPlugin::_get_export_option_warning(const Ref<EditorExportPlatform> &p_export_platform, const String &p_option_name) const {
	(void)p_export_platform;
	const Ref<EditorExportPreset> preset = get_export_preset();
	if (preset.is_null() || !preset->has(p_option_name)) {
		return String();
	}
	if (p_option_name == HAXE_OPTION_DEFINES) {
		for (const String &define : haxe_preset_string_list(preset->get(p_option_name))) {
			const String trimmed = define.strip_edges();
			if (trimmed.is_empty()) {
				continue;
			}
			if (trimmed.contains(" ") || trimmed.contains("\t")) {
				return vformat("The Haxe define '%s' contains whitespace. A define is a single `name` or `name=value` token.", trimmed);
			}
			if (trimmed.begins_with("-")) {
				return vformat("The Haxe define '%s' starts with '-'; enter only the define name (for example 'RELEASE'), not the `-D` flag. Use the extra arguments option for raw compiler flags.", trimmed);
			}
		}
	} else if (p_option_name == HAXE_OPTION_ARGUMENTS) {
		for (const String &argument : haxe_preset_string_list(preset->get(p_option_name))) {
			if (argument.strip_edges().is_empty()) {
				return "An empty raw compiler argument was given; remove it or fill it in.";
			}
		}
	} else if (p_option_name == HAXE_OPTION_DCE) {
		const int mode = (int)preset->get(p_option_name);
		if (mode < 0 || mode > 3) {
			return vformat("Unknown dead-code elimination mode %d; choose \"Project default\", \"full\", \"std\" or \"no\".", mode);
		}
	}
	return String();
}

void HaxeExportPlugin::_export_begin(const HashSet<String> &p_features, bool p_debug, const String &p_path, int p_flags) {
	(void)p_features;
	(void)p_path;
	(void)p_flags;

	metadata_packaged = false;

	// The export preset's custom features are Godot's compile time switches,
	// and GDScript reads them with `OS.has_feature`. Hand them to the build as
	// Haxe defines so a Haxe `#if MOBILE_BUTTONS` matches, and clear them again
	// in `_export_end()` so an editor build is unaffected.
	Ref<EditorExportPreset> feature_preset = get_export_preset();
	if (feature_preset.is_valid()) {
		Vector<String> features;
		for (const String &feature : feature_preset->get_custom_features().split(",")) {
			String name = feature.strip_edges();
			if (!name.is_empty()) {
				features.push_back(name);
			}
		}
		HaxeBuild::set_runtime_features(features);
	}
	// This preset's compiler configuration (its "Haxe" section). It layers on
	// the project settings, and it is what the build stamp records, so a
	// preset with different options compiles its own library instead of
	// reusing the editor's.
	const HaxeBuild::Options build_options = haxe_options_from_preset(feature_preset);

	Ref<EditorExportPlatform> platform = get_export_platform();
	if (platform.is_null()) {
		return;
	}

	// A project without Haxe sources is not this module's business; leaving it
	// alone keeps an ordinary Godot project exporting exactly as before. A
	// script from an installed haxelib counts too: a scene can reference a
	// library class without the project having any source of its own.
	if (HaxeProject::scan_sources().is_empty() && HaxeProject::get_library_global_classes().is_empty()) {
		return;
	}

	const String host = OS::get_singleton()->get_name();
	const String target = platform->get_os_name();
	const bool android = target == "Android";
	const bool web = target == "Web";
	// hxcpp produces a native shared library: for the host, for Android (which
	// hxcpp cross-compiles with the NDK), or for the web (which hxcpp compiles
	// with Emscripten into a WebAssembly side module). Any other target would
	// need another C++ toolchain, which this module does not provide, so it is
	// refused instead of packaging a library the target cannot load.
	const bool ios = target == "iOS";
	if (!android && !web && !ios && target != host) {
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
				vformat("The Haxe library is compiled for the host platform (%s), for Android, for the web and for iOS, so it cannot be packaged for %s.", host, target));
		return;
	}

	Ref<EditorExportPreset> preset = get_export_preset();

	Vector<String> abis;
	String ndk_root;
	// Which web variant the preset uses; only meaningful for a web export.
	String web_target = HaxeProject::WEB_TARGET;
	if (android) {
		for (const char *abi : ANDROID_ABIS) {
			if (preset.is_valid() && (bool)preset->get(vformat("architectures/%s", abi))) {
				abis.push_back(abi);
			}
		}
		if (abis.is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					TTR("No Android architecture is enabled, so no Haxe library can be packaged. Enable at least one architecture in the preset."));
			return;
		}

		// The game has to be able to load the Haxe library. A template built
		// from this engine carries the Haxe module; an official one does not,
		// and using it produces a game that fails later with "no loader found
		// for resource: ...Main.hx" or a missing native symbol, so the template
		// is checked here instead.
		const bool gradle_build = preset.is_valid() && (bool)preset->get("gradle_build/use_gradle_build");
		String template_path;
		if (!gradle_build && preset.is_valid()) {
			template_path = preset->get(p_debug ? "custom_template/debug" : "custom_template/release");
		}
		if (gradle_build) {
			const String build_directory = ExportTemplateManager::get_android_build_directory(preset);
			if (!DirAccess::dir_exists_absolute(build_directory)) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("This export uses a Gradle build, but the Android build template is not installed ('%s'). Install it from the Project menu and build it with a Godot engine that includes the Haxe module.", build_directory));
				return;
			}
			// The engine library lives in an AAR inside the installed build
			// template. If it cannot be identified, the export continues with a
			// warning rather than guessing; the user is told what to do.
			const String app_libs = build_directory.path_join("app").path_join("libs");
			const String libs = build_directory.path_join("libs");
			const bool app_has_haxe = template_contains_haxe(app_libs);
			if (!app_has_haxe && !template_contains_haxe(libs)) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_WARNING, TTR("Haxe"),
						TTR("Could not confirm that the Android build template contains the Haxe module. If the game reports that Haxe scripts cannot be loaded, rebuild the Android build template from this engine (Project > Install Android Build Template)."));
			} else if (!check_template_host_abi(platform, app_has_haxe ? app_libs : libs, "Android build")) {
				return;
			}
		} else {
			if (template_path.strip_edges().is_empty()) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("This project uses Haxe, but the export preset has no custom %s template, so the stock template is used and it cannot load Haxe scripts. "
								"Build an Android template from this engine (for example 'scons platform=android target=template_release') and set it as the preset's custom template.",
								p_debug ? "debug" : "release"));
				return;
			}
			if (!FileAccess::exists(template_path)) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("The custom export template '%s' does not exist.", template_path));
				return;
			}
			// An Android template is an APK whose native libraries are stored
			// deflated, so the marker check inflates the archive entries.
			if (!template_contains_haxe(template_path)) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("The export template '%s' was not built with the Haxe module, so the exported game could not load Haxe scripts. "
								"Build an Android template from this engine and set it as the preset's custom template.",
								template_path));
				return;
			}
			if (!check_template_host_abi(platform, template_path, "Android")) {
				return;
			}
		}

		ndk_root = find_android_ndk_root();
		if (ndk_root.is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					TTR("The Android NDK was not found, so the Haxe library cannot be cross-compiled. Set ANDROID_NDK_ROOT (or ANDROID_NDK_DIR) to the NDK folder, or point 'export/android/android_sdk_path' in the Editor Settings at the Android SDK that contains the NDK. Both the modern 'ndk/<version>/' and the legacy 'ndk-bundle/' layouts are accepted, as is a standalone 'android-ndk-rNN' install."));
			return;
		}
	} else if (web) {
		// The Haxe library is a WebAssembly side module, so the export needs a
		// template built with dynamic linking. In the web preset that is the
		// "Extensions Support" variant, which also selects the `web_dlink_*`
		// template name.
		if (preset.is_valid() && !(bool)preset->get("variant/extensions_support")) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					TTR("This project uses Haxe, whose game code is a WebAssembly module loaded at run time, but the preset was exported without 'Extensions Support'. Enable it in the web preset so a template with dynamic linking is used."));
			return;
		}

		// A threads-enabled template links its engine module with `-pthread`,
		// which makes its linear memory shared. A wasm module declares at link
		// time whether it shares the memory, and the browser refuses to
		// instantiate one whose declaration disagrees with the memory it is
		// given, so the Haxe library has to be linked for the same variant.
		const bool threads = preset.is_valid() && (bool)preset->get("variant/thread_support");
		web_target = threads ? HaxeProject::WEB_THREADS_TARGET : HaxeProject::WEB_TARGET;

		String template_path;
		if (preset.is_valid()) {
			template_path = String(preset->get(p_debug ? "custom_template/debug" : "custom_template/release")).strip_edges();
		}
		if (template_path.is_empty()) {
			const String name = vformat("web_dlink%s_%s.zip", threads ? "" : "_nothreads", p_debug ? "debug" : "release");
			template_path = find_installed_template(name);
			if (template_path.is_empty()) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("The web export template '%s' is not installed, so the game cannot load Haxe scripts. Build one from this engine with 'scons platform=web target=%s dlink_enabled=yes%s', install it in the export templates directory, or set it as the preset's custom template.",
								name, p_debug ? "template_debug" : "template_release", threads ? String() : String(" threads=no")));
				return;
			}
		}
		if (!FileAccess::exists(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The custom export template '%s' does not exist.", template_path));
			return;
		}
		// `dlink_enabled` moves the engine into `godot.side.wasm` and leaves a
		// small runtime as the main module. Without that split there is no
		// dynamic linker on the page, so the Haxe module cannot be loaded.
		if (!archive_has_entry(template_path, "godot.side.wasm")) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The web export template '%s' was not built with dynamic linking, so the exported game could not load the Haxe module. Build it with 'dlink_enabled=yes' (the 'Extensions Support' variant) from this engine.",
							template_path));
			return;
		}
		// A custom template can be the other variant from the one the preset
		// selects. A threaded build gives the engine a shared linear memory,
		// and a single-threaded Haxe library declares a non-shared one (and the
		// reverse), so the browser refuses to instantiate it with "mismatch in
		// shared state of memory" — after the page has started, as a load
		// failure rather than an export error.
		const int template_threads = HaxeExportPlugin::web_template_threads(template_path);
		if (template_threads >= 0 && (template_threads == 1) != threads) {
			const String expected = vformat("web_dlink%s_%s.zip", threads ? "" : "_nothreads", p_debug ? "debug" : "release");
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The web export template '%s' is a %s build, but 'Thread Support' is %s in the preset, so the Haxe library is compiled as a %s module and the page would reject it at load time ('mismatch in shared state of memory'). Set the preset's custom %s template to '%s', or change 'Thread Support' to match the template.",
							template_path, template_threads == 1 ? "multi-threaded" : "single-threaded",
							threads ? "enabled" : "disabled",
							threads ? "multi-threaded" : "single-threaded",
							p_debug ? "debug" : "release", expected));
			return;
		}
		// The template also has to contain this module, otherwise the game
		// cannot load `.hx` resources at all.
		if (!template_contains_haxe(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The web export template '%s' was not built with the Haxe module, so the exported game could not load Haxe scripts. Build a template from this engine and set it as the preset's custom template.",
							template_path));
			return;
		}
		if (!check_template_host_abi(platform, template_path, "web")) {
			return;
		}
		// hxcpp 4.3.2 added `setlocale(LC_ALL, "")` to its library bootstrap, so
		// a Haxe library built by it imports `setlocale` from the host page where
		// 4.3.0 only called `setlocale(LC_NUMERIC, "C")`. The runtime module
		// exports the symbol on a template built from this engine, but a custom
		// one might not, and Emscripten then fails the side module's first call
		// with a bare `TypeError: resolved is not a function` from the dynamic
		// linker instead of naming the missing import, so it is checked here.
		if (!web_template_exports_symbol(template_path, "setlocale")) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The web export template '%s' does not export 'setlocale', which a Haxe library built by hxcpp 4.3.2 or newer imports; the page would fail at load time with an unresolved-import error. "
							"Build the web template from this engine with dynamic linking ('scons platform=web dlink_enabled=yes target=%s'), or pin a project-local hxcpp 4.3.0 in the project's haxelib directory.",
							template_path, p_debug ? "template_debug" : "template_release"));
			return;
		}
	} else if (ios) {
		String template_path;
		if (preset.is_valid()) {
			template_path = preset->get(p_debug ? "custom_template/debug" : "custom_template/release");
		}
		if (template_path.strip_edges().is_empty()) {
			template_path = find_installed_template("ios.zip");
		}
		if (template_path.strip_edges().is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("This project uses Haxe, but no %s iOS export template is available, so the exported game could not load Haxe scripts. "
							"Build an iOS template from this engine and install it (or set it as the preset's custom template).",
							p_debug ? "debug" : "release"));
			return;
		}
		if (!FileAccess::exists(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The custom export template '%s' does not exist.", template_path));
			return;
		}
		if (!template_contains_haxe(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The export template '%s' was not built with the Haxe module, so the exported game could not load Haxe scripts. "
							"Build an iOS template from this engine and set it as the preset's custom template.",
							template_path));
			return;
		}
		if (!check_template_host_abi(platform, template_path, "iOS")) {
			return;
		}
	} else {
		// The game has to be able to load `.hx` resources, which only a
		// template built with this module can do.
		String template_path;
		if (preset.is_valid()) {
			template_path = preset->get(p_debug ? "custom_template/debug" : "custom_template/release");
		}
		if (template_path.strip_edges().is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("This project uses Haxe, but the export preset has no custom %s template, so the stock template is used and it cannot load Haxe scripts. "
							"Build a template from this engine (for example 'scons platform=linuxbsd target=template_release') and set it as the preset's custom template.",
							p_debug ? "debug" : "release"));
			return;
		}
		if (!FileAccess::exists(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The custom export template '%s' does not exist.", template_path));
			return;
		}
		if (!template_contains_haxe(template_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The export template '%s' was not built with the Haxe module, so the exported game could not load Haxe scripts. "
							"Build a template from this engine and set it as the preset's custom template.",
							template_path));
			return;
		}
		if (!check_template_host_abi(platform, template_path, "host")) {
			return;
		}
	}

	// The game library (no editor-only classes) is what an exported game
	// loads; debug exports carry the debug configuration, release exports the
	// release one.
	const bool release = !p_debug;
	// Keep a progress entry alive across the compile so the export shows what
	// it is doing instead of freezing. One step per library produced.
	HaxeBuildProgress build_progress(TTR("Compiling Haxe library"), android ? MAX((int)abis.size(), 1) : 1);
	int build_step = 0;
	if (android) {
		for (const String &abi : abis) {
			build_progress.step(vformat(TTR("Compiling the Haxe library for Android %s..."), abi), build_step++);
			HaxeBuild::Result result = HaxeBuild::build(release, false, false, abi, ndk_root, build_options);
			if (!result.success) {
				String message = vformat("The Haxe project could not be compiled for Android %s, so the exported game cannot run its scripts.\n%s", abi, result.message);
				String errors = format_build_errors(result);
				if (!errors.is_empty() && !message.contains(errors)) {
					message += "\n" + errors;
				}
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"), message);
				return;
			}
			if (!FileAccess::exists(result.library_path)) {
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
						vformat("The compiled Haxe library for Android %s is missing at '%s'.", abi, result.library_path));
				return;
			}
			// Godot stores the library under lib/<abi>/ in the APK, and the
			// name must keep the `lib` prefix so the dynamic linker can resolve
			// the soname the game opens.
			add_shared_object(result.library_path, Vector<String>{ abi });

			// The library links the native shared objects the Haxe libraries it
			// uses need. On Android those are not part of the system, so the
			// ones bundled inside the project are shipped too, under the soname
			// the dynamic linker looks up (a bundled `libvlc-64.so` declares the
			// soname `libvlc.so`, which is how the library names it).
			Vector<String> missing;
			const Vector<HaxeProject::NativeLibrary> native_libraries = HaxeProject::resolve_native_libraries(result.library_path, abi, &missing);
			for (const HaxeProject::NativeLibrary &native : native_libraries) {
				add_shared_object(native.path, Vector<String>{ abi }, native.name);
				platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, TTR("Haxe"),
						vformat("Resolved the native dependency '%s' ('%s') for Android %s; it is packaged unless the export template already provides it.", native.name, native.path.get_file(), abi));
			}
			if (!missing.is_empty()) {
				// Names that are not bundled are expected to come from the
				// platform (`libc.so`, `liblog.so`, ...), so this is verbose
				// only.
				print_verbose(vformat("Haxe: Android %s dependencies not bundled with the project (assumed to be provided by the system): %s.",
						abi, String(", ").join(missing)));
			}

			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, TTR("Haxe"),
					vformat("Packaged the compiled Haxe library for Android %s ('%s').", abi, result.library_path.get_file()));
		}
	} else if (web) {
		build_progress.step(TTR("Compiling the Haxe library for the web..."), build_step++);
		HaxeBuild::Result result = HaxeBuild::build(release, false, false, web_target, String(), build_options);
		if (!result.success) {
			String message = vformat("The Haxe project could not be compiled for the web, so the exported game cannot run its scripts.\n%s", result.message);
			String errors = format_build_errors(result);
			if (!errors.is_empty() && !message.contains(errors)) {
				message += "\n" + errors;
			}
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"), message);
			return;
		}
		if (!FileAccess::exists(result.library_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The compiled Haxe library for the web is missing at '%s'.", result.library_path));
			return;
		}
		// The web exporter copies every shared object next to index.html and
		// lists it in the page configuration, so `dlopen("<Name>.so")` finds the
		// module by name in the browser's virtual file system.
		add_shared_object(result.library_path, Vector<String>());
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, TTR("Haxe"),
				vformat("Packaged the compiled Haxe library for the web ('%s').", result.library_path.get_file()));
	} else if (ios) {
		build_progress.step(TTR("Compiling the Haxe library for iOS..."), build_step++);
		HaxeBuild::Result result = HaxeBuild::build(release, false, false, HaxeProject::IOS_TARGET, String(), build_options);
		if (!result.success) {
			String message = vformat("The Haxe project could not be compiled for iOS, so the exported game cannot run its scripts.\n%s", result.message);
			String errors = format_build_errors(result);
			if (!errors.is_empty() && !message.contains(errors)) {
				message += "\n" + errors;
			}
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"), message);
			return;
		}
		if (!FileAccess::exists(result.library_path)) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The compiled Haxe static library for iOS is missing at '%s'.", result.library_path));
			return;
		}
		add_apple_embedded_platform_project_static_lib(result.library_path);
		add_apple_embedded_platform_linker_flags("-force_load $(SRCROOT)/" + result.library_path.get_file());
		add_apple_embedded_platform_linker_flags("-Wl,-export_dynamic");
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, TTR("Haxe"),
				vformat("Linked the compiled Haxe static library into the app ('%s').", result.library_path.get_file()));
	} else {
		build_progress.step(TTR("Compiling the Haxe library..."), build_step++);
		HaxeBuild::Result result = HaxeBuild::build(release, false, false, String(), String(), build_options);
		if (!result.success) {
			String message = vformat("The Haxe project could not be compiled, so the exported game cannot run its scripts.\n%s", result.message);
			String errors = format_build_errors(result);
			if (!errors.is_empty() && !message.contains(errors)) {
				message += "\n" + errors;
			}
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"), message);
			return;
		}

		Ref<FileAccess> file = FileAccess::open(result.library_path, FileAccess::READ);
		if (file.is_null()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The compiled Haxe library is missing at '%s'.", result.library_path));
			return;
		}
		Vector<uint8_t> contents = file->get_buffer(file->get_length());
		if (contents.is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Haxe"),
					vformat("The compiled Haxe library at '%s' is empty.", result.library_path));
			return;
		}

		const String packaged = HaxeProject::get_packaged_library_path();
		add_file(packaged, contents, false);
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, TTR("Haxe"),
				vformat("Packaged the compiled Haxe library as '%s'.", packaged));
	}

	// The class descriptions the game needs to attach and resolve scripts. The
	// `.hx` resources are replaced by empty stubs in `_export_file()`, so this
	// manifest is what keeps the engine's class discovery working without
	// shipping the source.
	add_file(HaxeProject::get_packaged_metadata_path(), HaxeProject::serialize_script_metadata().to_utf8_buffer(), false);
	metadata_packaged = true;

	// A library global class is a script the same way a project script is, but
	// its source lives in the project `haxelib/` directory, which is
	// `.gdignore`d. The per-file exporter therefore never sees it, so its stub
	// is added here: a scene that references `res://haxelib/.../Name.hx` finds
	// an empty resource, and `HaxeScript::load_source_code()` resolves it from
	// the manifest above (exactly like a project script's stub). The manifest
	// entry for each library class is written by `serialize_script_metadata()`.
	const Vector<HaxeProject::LibraryGlobalClass> library_classes = HaxeProject::get_library_global_classes();
	for (const HaxeProject::LibraryGlobalClass &library : library_classes) {
		if (!library.path.begins_with("res://")) {
			continue;
		}
		add_file(library.path, String("\n").to_utf8_buffer(), false);
	}
}

void HaxeExportPlugin::_export_file(const String &p_path, const String &p_type, const HashSet<String> &p_features) {
	(void)p_type;
	(void)p_features;

	// A game needs the compiled class and its metadata, not the Haxe source.
	// An empty line is used instead of an empty file because an empty resource
	// makes the engine emit a spurious error (the same trick Godot's C#
	// exporter uses).
	if (!metadata_packaged || p_path.get_extension().to_lower() != "hx") {
		return;
	}
	const Vector<uint8_t> stub = String("\n").to_utf8_buffer();
	add_file(p_path, stub, false);
	skip();
}

void HaxeExportPlugin::_export_end() {
	metadata_packaged = false;
	// Drop the export preset's features again (see `_export_begin`), so a
	// later editor build does not inherit defines that only apply to the game.
	HaxeBuild::set_runtime_features(Vector<String>());
}
