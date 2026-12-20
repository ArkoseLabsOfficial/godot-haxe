/**************************************************************************/
/*  haxe_build.h                                                          */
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

#pragma once

#include "haxe_source.h"

#include "core/io/file_access.h"
#include "core/object/script_language.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/templates/pair.h"
#include "core/templates/vector.h"

class HaxeProcess {
	Ref<FileAccess> stdout_pipe;
	Ref<FileAccess> stderr_pipe;
	ProcessID pid = 0;
	PackedByteArray raw_output;
	Error start_error = OK;
	int exit_code = -1;
	bool started = false;
	bool finished = false;

	void _read_pipes();

public:
	Error start(const String &p_executable, const List<String> &p_arguments, const String &p_haxelib_path = String(), const Vector<Pair<String, String>> &p_environment = Vector<Pair<String, String>>());
	bool poll();
	bool is_running() const { return started && !finished; }
	bool is_finished() const { return finished; }
	Error get_start_error() const { return start_error; }
	int get_exit_code() const { return exit_code; }
	String get_output() const;
	void kill();
};

class HaxeBuild {
public:
	struct Result {
		bool success = false;
		bool up_to_date = false;
		String library_path;
		String message;
		String raw_output;
		int exit_code = 0;
		Vector<ScriptLanguage::ScriptError> errors;
		Vector<ScriptLanguage::ScriptError> warnings;

		static Result failed(const String &p_message) {
			Result result;
			result.message = p_message;
			return result;
		}
	};

	struct Library {
		String name;
		String version;
		String path;
		String class_path;
		bool global = false;
		bool declared = false;
	};

	struct Options {
		String dce;
		Vector<String> defines;
		Vector<String> arguments;

		Options resolved() const;
		bool is_default() const;
	};

	static Error resolve_dependencies(Vector<Library> &r_libraries, String &r_error);

	static void list_installed_libraries(Vector<Library> &r_libraries);

	static Result build(bool p_release, bool p_editor, bool p_force = false, const String &p_abi = String(), const String &p_ndk_root = String(), const Options &p_options = Options());

	static Vector<String> collect_display_arguments();

	static Vector<String> android_compiler_defines(const String &p_abi, const String &p_ndk_root);

	static Vector<String> ios_compiler_defines(bool p_simulator);

	static String find_android_ndk(const String &p_hint);

	static Vector<String> host_arch_defines();

	static Vector<String> web_compiler_defines(const String &p_hxcpp_config_path);

	static String write_web_hxcpp_config(bool p_release, bool p_editor, const String &p_abi);

	static const char *SETTING_WEB_EMCC;

	static bool resolve_web_emcc(const String &p_setting, const String &p_emsdk, const String &p_path, String &r_emcc, String &r_error);

	static bool check_web_toolchain(String &r_error, String *r_emcc = nullptr);

	static Vector<Pair<String, String>> web_toolchain_environment(const String &p_emcc);

	static String path_list_separator();

	static String web_toolchain_identity(const String &p_emcc);

#ifdef TOOLS_ENABLED
	static void register_web_editor_settings();
#endif

	static Vector<String> collect_arguments(bool p_release, bool p_editor, const Vector<Library> &p_libraries, const Vector<HaxeClassInfo> &p_script_classes, Vector<Pair<String, String>> &r_class_path_aliases, const String &p_abi = String(), const String &p_ndk_root = String(), const Options &p_options = Options());

	static Vector<String> options_arguments(const Options &p_options);

	static String get_compile_haxelib_path();

	static bool is_build_required(bool p_release, bool p_editor, const String &p_abi = String(), const Options &p_options = Options());

	static String current_stamp(bool p_release, bool p_editor, const String &p_abi = String(), const Options &p_options = Options());

	static String library_edit_signature(const String &p_class_path);

	static Error install_library(const String &p_name, const String &p_version, bool p_skip_dependencies, String &r_output);
	static Error update_library(const String &p_name, String &r_output);
	static Error remove_library(const String &p_name, String &r_output);

	static Error prepare_haxelib_repository(String &r_output);
	static List<String> install_arguments(const String &p_name, const String &p_version, bool p_skip_dependencies);
	static List<String> update_arguments(const String &p_name);
	static List<String> remove_arguments(const String &p_name);
	static List<String> git_arguments(const String &p_name, const String &p_url, const String &p_branch);
	static List<String> version_arguments(const String &p_name, const String &p_version);
	static Error record_installed_library(const String &p_name, const String &p_version, String &r_output, bool p_replace_version = false);
	static Error forget_removed_library(const String &p_name, String &r_output);
	static int parse_progress(const String &p_output);

	static void list_library_versions(const String &p_name, Vector<String> &r_versions);

	static Vector<String> parse_available_versions(const String &p_output);

	static void set_runtime_features(const Vector<String> &p_features);

	static String check_toolchain();

	static Vector<String> missing_hxcpp_toolchain_files(const String &p_hxcpp_dir);

	static String check_hxcpp_toolchain_integrity();

	static String hxcpp_tool_problem();

	static String ensure_hxcpp_tool();

	static Vector<String> parse_extra_params(const String &p_contents);

	static Vector<String> normalize_extra_arguments(const Vector<String> &p_arguments);

	static String serialize_hxml_arguments(const List<String> &p_arguments);

	static String format_errors(const Result &p_result);

	static String get_last_build_log();

	static String generate_boot_class(const Vector<HaxeClassInfo> &p_classes, const Vector<String> &p_library_classes = Vector<String>());

	static int read_toolchain_abi_version(const String &p_toolchain_dir);

	static void parse_diagnostics(const String &p_output, const Vector<Pair<String, String>> &p_class_path_aliases, Result &r_result);

private:
	friend class HaxeBuildSession;

	static String build_stamp(bool p_release, bool p_editor, const String &p_abi, const Options &p_options = Options());
	static String read_library_version(const String &p_library_dir, const String &p_requested);
};

class HaxeBuildSession {
	bool running = false;
	bool finished = false;

	HaxeProcess process;
	HaxeBuild::Result result;

	String stamp;
	String stamp_path;
	String output_path;
	String versioned_path;
	String abi;
	String ndk_root;
	HaxeBuild::Options options;
	String web_emcc;
	String web_toolchain;
	Vector<Pair<String, String>> class_path_aliases;
	Vector<Pair<String, String>> child_environment;

	void prepare(bool p_release, bool p_editor, bool p_force);
	void finish();
	void record_web_toolchain();

public:
	~HaxeBuildSession();

	void start(bool p_release, bool p_editor, bool p_force = false, const String &p_abi = String(), const String &p_ndk_root = String(), const HaxeBuild::Options &p_options = HaxeBuild::Options());
	bool poll();
	bool is_running() const { return running; }
	bool is_finished() const { return finished; }
	String get_output() const { return process.get_output(); }
	const HaxeBuild::Result &get_result() const { return result; }
	void cancel();
};
