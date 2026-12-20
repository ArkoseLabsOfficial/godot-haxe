/**************************************************************************/
/*  haxe_project.h                                                        */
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

#include "core/os/mutex.h"
#include "core/string/ustring.h"
#include "core/templates/hash_map.h"

class HaxeProject {
public:
	static const char *const WEB_TARGET;
	static const char *const WEB_THREADS_TARGET;
	static const char *const IOS_TARGET;
	static const char *const IOS_SIMULATOR_TARGET;
	static bool is_web_target(const String &p_abi);
	static bool is_web_threads_target(const String &p_abi);
	static bool is_ios_target(const String &p_abi);
	static bool is_ios_simulator_target(const String &p_abi);

	static const char *SETTING_SOURCE_DIR;
	static const char *SETTING_SOURCE_DIRS;
	static const char *SETTING_HAXELIB_DIR;
	static const char *SETTING_BUILD_DIR;
	static const char *SETTING_HAXE_EXECUTABLE;
	static const char *SETTING_HAXELIB_EXECUTABLE;
	static const char *SETTING_DEFINES;
	static const char *SETTING_EXTRA_ARGS;
	static const char *SETTING_DCE;
	static const char *SETTING_ALLOW_GLOBAL_HAXELIB;
	static const char *SETTING_BUILD_ON_RUN;
	static const char *SETTING_RELOAD_ON_SAVE;
	static const char *SETTING_DEBUG_SYMBOLS;
	static const char *SETTING_SOLUTION_ENABLED;

	enum ExternalEditor {
		EXTERNAL_EDITOR_NONE,
		EXTERNAL_EDITOR_VSCODE,
		EXTERNAL_EDITOR_RIDER,
		EXTERNAL_EDITOR_CUSTOM,
	};
	static const char *SETTING_EXTERNAL_EDITOR;
	static const char *SETTING_CUSTOM_EXEC_PATH;
	static const char *SETTING_CUSTOM_EXEC_ARGS;
	static ExternalEditor get_external_editor();
	static bool has_external_editor();

	static Vector<String> external_editor_command(ExternalEditor p_editor, const String &p_exec_path, const String &p_exec_args, const String &p_path, int p_line, int p_col);

	static Vector<String> external_editor_command(const String &p_path, int p_line, int p_col);

#ifdef TOOLS_ENABLED
	static void register_editor_settings();
#endif

	static void register_project_settings();

	static String get_project_root();
	struct SourceDir {
		String path; // Absolute.
		bool enabled = true;
	};

	static Vector<SourceDir> get_source_directories();
	static Vector<String> get_source_dirs();
	static String get_source_dir();
	static bool is_source_file(const String &p_path);
	static String get_package_for_path(const String &p_path);
	static String get_haxelib_dir();
	static String get_build_dir();
	static String get_config_dir(bool p_release, bool p_editor, const String &p_abi = String());
	static String get_output_library_path(bool p_release, bool p_editor, const String &p_abi = String());
	static String get_versioned_library_path(bool p_release, bool p_editor, const String &p_stamp, const String &p_abi = String());
	static String get_generated_dir(bool p_release, bool p_editor, const String &p_abi = String());
	static String get_web_hxcpp_config_path(bool p_release, bool p_editor, const String &p_abi = WEB_TARGET);
	static String get_library_file_name(const String &p_abi = String());
	static String get_hxcpp_output_file_name(const String &p_abi = String());
	static String get_library_base_name();
	static String get_android_library_soname();

	static String get_packaged_library_path();
	static String extract_packaged_library();

	static String get_haxe_executable();
	static String get_haxelib_executable();
	static Vector<String> get_defines();
	static Vector<String> get_extra_args();
	static String get_dce();
	static bool allows_global_haxelib();
	static bool build_on_run();
	static bool reload_on_save();
	static bool debug_symbols_enabled(bool p_release);

	static String get_solution_path();
	static String serialize_solution();
	static Error write_solution_file();
	static bool check_solution_file(String &r_error);
	static bool has_solution();
	static String create_solution();
	static void invalidate_solution_cache();

	static Error remove_directory(const String &p_path);
	static void prune_directory(const String &p_root, int p_keep, const String &p_always_keep = String());
	static void prune_caches(const String &p_keep_support_dir = String());

	static Vector<String> scan_sources();
	static bool get_class_info(const String &p_path, HaxeClassInfo &r_info);
	static bool get_class_info_by_name(const String &p_name, HaxeClassInfo &r_info, String *r_path = nullptr);
	static bool resolve_class_info_by_name(const String &p_name, HaxeClassInfo &r_info, String *r_path = nullptr, bool *r_from_library = nullptr);
	static Vector<HaxeClassInfo> get_all_classes();
	static void invalidate(const String &p_path = String());
	static void cache_class_info(const HaxeClassInfo &p_info);

	static String serialize_script_metadata();
	static bool load_packaged_script_metadata();
	static bool load_script_metadata(const String &p_path);
	static String get_packaged_metadata_path();

	static bool uses_packaged_metadata();
	static void reset_packaged_metadata_state();
	static void set_packaged_metadata_for_testing(bool p_enabled);
	static uint64_t get_index_rebuild_count();

	static String resolve_native_base(const HaxeClassInfo &p_info);

	static Vector<String> get_library_script_classes();
	struct LibraryGlobalClass {
		String name;
		String fq_name;
		String path;
		String native_base;
		bool is_abstract = false;
		bool is_tool = false;
	};
	static Vector<LibraryGlobalClass> get_library_global_classes();
	static void sync_library_global_classes();
	static String get_global_class_name(const String &p_path, String *r_base_type = nullptr, String *r_icon_path = nullptr, bool *r_is_abstract = nullptr, bool *r_is_tool = nullptr);

	struct NativeLibrary {
		String name;
		String path;
	};

	static Vector<NativeLibrary> resolve_native_libraries(const String &p_library_path, const String &p_abi, Vector<String> *r_missing = nullptr);

	static String initialize_project();

	static void ensure_editor_ignore(const String &p_dir);

	static String get_space_free_state_dir(const String &p_leaf);

	static bool project_state_is_space_free();

	struct Dependency {
		String name;
		String version;
	};

	static String get_manifest_path();
	static Error load_manifest(Vector<Dependency> &r_dependencies, String &r_error);
	static Error save_manifest(const Vector<Dependency> &p_dependencies, String &r_error);
	static String serialize_manifest(const Vector<Dependency> &p_dependencies);

private:
	struct CacheEntry {
		uint64_t modified = 0;
		HaxeClassInfo info;
		bool stale = false;
	};

	struct SecondaryEntry {
		String path;
		String type_name;
	};

	static Mutex cache_mutex;
	static HashMap<String, CacheEntry> cache;
	static HashMap<String, String> name_to_path;
	static HashMap<String, SecondaryEntry> secondary_types;
	static bool index_valid;
	static uint64_t index_build_time;
	static bool packaged_metadata_loaded;
	static Vector<String> indexed_files;
	static uint64_t index_check_time;

	static void rebuild_index();
	static void ensure_index();
	static void index_secondary_types(const HaxeClassInfo &p_info);
	static void drop_names_for_path(const HaxeClassInfo &p_info, const String &p_path);
	static uint64_t file_modified_time(const String &p_path);
};
