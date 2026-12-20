/**************************************************************************/
/*  haxe_editor_plugin.cpp                                                */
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

#include "haxe_editor_plugin.h"

#include "../haxe_build.h"
#include "../haxe_language.h"
#include "../haxe_project.h"
#include "haxe_build_panel.h"
#include "haxe_libraries_panel.h"
#include "haxe_source_panel.h"

#include "core/io/asset_library.h"
#include "core/object/callable_mp.h"
#include "core/templates/hash_set.h"
#include "editor/editor_log.h"
#include "editor/editor_node.h"
#include "editor/run/run_instances_dialog.h"
#include "editor/settings/editor_settings.h"
#include "editor/settings/project_settings_editor.h"
#include "main/main.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/label.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/tab_container.h"
#include "scene/gui/text_edit.h"
#include "scene/main/timer.h"
#include "servers/display/display_server.h"

namespace {

String normalize_path(const String &p_path) {
	if (p_path.is_empty()) {
		return p_path;
	}
	String path = p_path;
	if (path.begins_with("file://")) {
		path = path.substr(7).uri_decode();
	}
	String root = HaxeProject::get_project_root();
	if (!root.is_empty() && path.begins_with(root)) {
		String relative = path.substr(root.length());
		if (relative.begins_with("/")) {
			relative = relative.substr(1);
		}
		return "res://" + relative;
	}
	return path;
}

Vector<String> run_feature_tags() {
	Vector<String> features;
	RunInstancesDialog *dialog = RunInstancesDialog::get_singleton();
	if (dialog != nullptr) {
		return dialog->get_run_features(0);
	}
	EditorSettings *settings = EditorSettings::get_singleton();
	if (settings == nullptr) {
		return features;
	}
	const String main_text = settings->get_project_metadata("debug_options", "run_main_feature_tags", "");
	String raw_text = main_text;
	if ((bool)settings->get_project_metadata("debug_options", "multiple_instances_enabled", false)) {
		TypedArray<Dictionary> stored = settings->get_project_metadata("debug_options", "run_instances_config", TypedArray<Dictionary>());
		if (stored.size() > 0) {
			const Dictionary first = stored[0];
			const String instance_tags = first.get("features", String());
			if ((bool)first.get("override_features", false)) {
				raw_text = instance_tags;
			} else {
				raw_text = main_text + "," + instance_tags;
			}
		}
	}
	for (const String &feature : raw_text.split(",")) {
		String trimmed = feature.strip_edges();
		if (!trimmed.is_empty() && !features.has(trimmed)) {
			features.push_back(trimmed);
		}
	}
	return features;
}

} //namespace

bool HaxeAssetLibraryDebuggerPlugin::has_capture(const String &p_capture) const {
	return p_capture == "asset_library";
}

bool HaxeAssetLibraryDebuggerPlugin::capture(const String &p_message, const Array &p_data, int p_session) {
	return apply_capture(p_message, p_data);
}

bool HaxeAssetLibraryDebuggerPlugin::apply_capture(const String &p_message, const Array &p_data) {
	AssetLibrary *library = AssetLibrary::get_singleton();
	if (library == nullptr) {
		return false;
	}
	if (p_message == "asset_library:register" && p_data.size() >= 4) {
		const String name = p_data[0];
		const Array paths = p_data[1];
		Vector<String> base_paths;
		for (int i = 0; i < paths.size(); i++) {
			base_paths.push_back(paths[i]);
		}
		if (library->register_paths(name, base_paths, (bool)p_data[2], (bool)p_data[3]) == OK) {
			return true;
		}
	}
	if (p_message == "asset_library:unregister" && p_data.size() >= 1) {
		library->unregister_path(p_data[0]);
		return true;
	}
	return false;
}

HaxeEditorPlugin::HaxeEditorPlugin() {
	set_process(false);

	build_panel = memnew(HaxeBuildPanel);
	build_panel->set_callbacks(
			callable_mp(this, &HaxeEditorPlugin::_build).bind(false),
			callable_mp(this, &HaxeEditorPlugin::_build).bind(true),
			callable_mp(this, &HaxeEditorPlugin::_create_solution),
			callable_mp(this, &HaxeEditorPlugin::_open_libraries));
	build_panel->set_status_text(TTR("Haxe is ready."));

	libraries_panel = memnew(HaxeLibrariesPanel);
	source_panel = memnew(HaxeSourcePanel);

	asset_library_debugger.instantiate();

	poll_timer = memnew(Timer);
	poll_timer->set_wait_time(0.4);
	poll_timer->set_autostart(true);
	poll_timer->connect("timeout", callable_mp(this, &HaxeEditorPlugin::_poll));
	add_child(poll_timer);
}

HaxeEditorPlugin::~HaxeEditorPlugin() {
	if (build_panel != nullptr) {
		memdelete(build_panel);
		build_panel = nullptr;
	}
	if (libraries_panel != nullptr) {
		memdelete(libraries_panel);
		libraries_panel = nullptr;
	}
	if (source_panel != nullptr) {
		memdelete(source_panel);
		source_panel = nullptr;
	}
}

String HaxeEditorPlugin::get_plugin_name() const {
	return "Haxe";
}

void HaxeEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			tool_submenu = memnew(PopupMenu);
			tool_submenu->set_name("Haxe");
			tool_submenu->add_item(TTR("Create Solution"), TOOL_MENU_CREATE_SOLUTION);
			tool_submenu->add_item(TTR("Build Project"), TOOL_MENU_BUILD);
			tool_submenu->add_item(TTR("Rebuild Project"), TOOL_MENU_REBUILD);
			tool_submenu->add_separator();
			tool_submenu->add_item(TTR("Libraries..."), TOOL_MENU_LIBRARIES);
			tool_submenu->connect("id_pressed", callable_mp(this, &HaxeEditorPlugin::_tool_menu_pressed));
			add_tool_submenu_item("Haxe", tool_submenu);
			add_dock(build_panel);
			add_debugger_plugin(asset_library_debugger);

			_add_source_tab();
			if (HaxeProject::has_solution()) {
				_add_libraries_tab();
				HaxeProject::sync_library_global_classes();
			}

			_update_status();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			remove_tool_menu_item("Haxe");
			tool_submenu = nullptr;
			remove_dock(build_panel);
			remove_debugger_plugin(asset_library_debugger);
			if (source_panel_added) {
				remove_control_from_container(CONTAINER_PROJECT_SETTING_TAB_RIGHT, source_panel);
				source_panel_added = false;
			}
			if (libraries_panel_added) {
				remove_control_from_container(CONTAINER_PROJECT_SETTING_TAB_RIGHT, libraries_panel);
				libraries_panel_added = false;
			}
		} break;
	}
}

bool HaxeEditorPlugin::_apply_build_result(const HaxeBuild::Result &p_result, String &r_error) {
	for (const ScriptLanguage::ScriptError &error : p_result.errors) {
		Message message;
		message.path = normalize_path(error.path);
		message.line = error.line > 0 ? error.line : 1;
		message.column = error.column > 0 ? error.column : 1;
		message.text = error.message;
		message.kind = MESSAGE_ERROR;
		build_messages.push_back(message);
	}
	for (const ScriptLanguage::ScriptError &warning : p_result.warnings) {
		Message message;
		message.path = normalize_path(warning.path);
		message.line = warning.line > 0 ? warning.line : 1;
		message.column = warning.column > 0 ? warning.column : 1;
		message.text = warning.message;
		message.kind = MESSAGE_WARNING;
		build_messages.push_back(message);
	}
	if (!p_result.success && build_messages.is_empty()) {
		Message message;
		message.text = p_result.message.is_empty() ? TTR("The build failed.") : p_result.message;
		message.kind = MESSAGE_ERROR;
		build_messages.push_back(message);
	}

	if (p_result.success) {
		if (p_result.up_to_date) {
			build_panel->set_status_text(TTR("Haxe build is up to date."));
		} else {
			build_panel->set_status_text(vformat(TTR("Haxe build finished: %s"), p_result.library_path));
		}
		HaxeProject::sync_library_global_classes();
	} else {
		r_error = p_result.message;
		build_panel->set_status_text(vformat(TTR("Haxe build failed: %s"), p_result.message));
	}
	_refresh_messages();
	_update_build_log();
	return p_result.success;
}

void HaxeEditorPlugin::_set_building(bool p_building) {
	build_panel->set_building(p_building);
}

void HaxeEditorPlugin::_build(bool p_force) {
	build_panel->make_visible();

	if (!HaxeProject::has_solution()) {
		_show_status_error(TTR("No Haxe solution yet. Use Haxe: Create Solution first."));
		return;
	}

	HaxeLanguage *language = HaxeLanguage::get_singleton();
	if (language == nullptr) {
		return;
	}
	if (language->has_build_session()) {
		return;
	}

	build_messages.clear();
	String problem = HaxeBuild::check_toolchain();
	toolchain_checked = true;
	toolchain_problem = problem;
	if (!problem.is_empty()) {
		_show_status_error(problem);
		return;
	}

	if (!language->start_build(false, true, p_force)) {
		return;
	}
	_build_started(TTR("Building the Haxe project..."));
}

bool HaxeEditorPlugin::build() {
	if (!HaxeProject::has_solution()) {
		return true;
	}
	if (!HaxeProject::build_on_run()) {
		return true;
	}
	if (run_build_active) {
		return false;
	}

	HaxeLanguage *language = HaxeLanguage::get_singleton();
	if (language == nullptr) {
		return true;
	}

	String problem = HaxeBuild::check_toolchain();
	toolchain_checked = true;
	toolchain_problem = problem;
	if (!problem.is_empty()) {
		_show_status_error(problem);
		return false;
	}

	build_messages.clear();
	build_panel->make_visible();
	build_panel->set_status_text(TTR("Building the Haxe project before running..."));
	force_diagnostics_update = true;
	_refresh_messages();
	_update_build_log();

	run_build_active = true;
	while (language->is_building()) {
		language->poll_build();
		OS::get_singleton()->delay_usec(2000);
	}
	if (language->has_build_session()) {
		(void)language->take_build_result();
	}
	HaxeBuild::set_runtime_features(run_feature_tags());
	if (!language->start_build(false, false, false)) {
		HaxeBuild::set_runtime_features(Vector<String>());
		run_build_active = false;
		String error;
		_apply_build_result(HaxeBuild::Result::failed(TTR("The Haxe build could not be started.")), error);
		return false;
	}
	HaxeBuild::set_runtime_features(Vector<String>());

	bool pump = DisplayServer::get_singleton()->can_any_window_draw();
	while (language->is_building()) {
		language->poll_build();
		if (!language->is_building()) {
			break;
		}
		_update_build_log();
		if (pump) {
			DisplayServer::get_singleton()->process_events();
			Main::force_redraw();
			if (Main::iteration()) {
				pump = false;
			}
		} else {
			OS::get_singleton()->delay_usec(2000);
		}
	}
	run_build_active = false;

	HaxeBuild::Result result = language->take_build_result();
	String error;
	bool success = _apply_build_result(result, error);
	if (!success) {
		ERR_PRINT(vformat("Haxe build failed, not running the project: %s", error));
		build_panel->make_visible();
	}
	return success;
}

bool HaxeEditorPlugin::build_solutions() {
	if (!Main::is_cmdline_tool()) {
		return true;
	}
	if (!HaxeProject::has_solution()) {
		return true;
	}
	String error;
	String problem = HaxeBuild::check_toolchain();
	if (!problem.is_empty()) {
		ERR_PRINT(vformat("Haxe toolchain is not usable: %s", problem));
		return false;
	}
	HaxeBuild::Result result = HaxeLanguage::get_singleton()->build_project(false, true, false, error);
	if (!result.success) {
		ERR_PRINT(vformat("Haxe build failed: %s", error));
		return false;
	}
	return true;
}

void HaxeEditorPlugin::_add_source_tab() {
	ProjectSettingsEditor *project_settings = ProjectSettingsEditor::get_singleton();
	if (project_settings == nullptr || source_panel_added) {
		return;
	}
	source_panel->set_name(TTRC("Haxe"));
	add_control_to_container(CONTAINER_PROJECT_SETTING_TAB_RIGHT, source_panel);
	source_panel_added = true;
	source_panel->refresh();
	TabContainer *tabs = project_settings->get_tabs();
	if (tabs != nullptr) {
		int plugin_index = -1;
		for (int i = 0; i < tabs->get_child_count(); i++) {
			if (tabs->get_child(i)->is_class("EditorPluginSettings")) {
				plugin_index = i;
				break;
			}
		}
		if (plugin_index >= 0) {
			tabs->move_child(source_panel, plugin_index + 1);
		}
	}
}

void HaxeEditorPlugin::_add_libraries_tab() {
	ProjectSettingsEditor *project_settings = ProjectSettingsEditor::get_singleton();
	if (project_settings == nullptr || libraries_panel_added) {
		return;
	}
	libraries_panel->set_name(TTRC("Haxelib"));
	add_control_to_container(CONTAINER_PROJECT_SETTING_TAB_RIGHT, libraries_panel);
	libraries_panel_added = true;
	TabContainer *tabs = project_settings->get_tabs();
	if (tabs != nullptr) {
		int plugin_index = -1;
		for (int i = 0; i < tabs->get_child_count(); i++) {
			if (tabs->get_child(i)->is_class("EditorPluginSettings")) {
				plugin_index = i;
				break;
			}
		}
		if (plugin_index >= 0) {
			tabs->move_child(libraries_panel, plugin_index + (source_panel_added ? 2 : 1));
		}
	}
}

void HaxeEditorPlugin::_tool_menu_pressed(int p_id) {
	switch (p_id) {
		case TOOL_MENU_CREATE_SOLUTION:
			_create_solution();
			break;
		case TOOL_MENU_BUILD:
			_build(false);
			break;
		case TOOL_MENU_REBUILD:
			_build(true);
			break;
		case TOOL_MENU_LIBRARIES:
			_open_libraries();
			break;
	}
}

void HaxeEditorPlugin::_create_solution() {
	String error = HaxeProject::create_solution();
	if (!error.is_empty()) {
		ERR_PRINT(vformat("Cannot create the Haxe solution: %s", error));
		_show_status_error(error);
		return;
	}
	libraries_panel->refresh();
	_add_source_tab();
	source_panel->refresh();
	_add_libraries_tab();
	HaxeProject::sync_library_global_classes();
	_update_status();
}

void HaxeEditorPlugin::_open_libraries() {
	if (!HaxeProject::has_solution()) {
		_show_status_error(TTR("No Haxe solution yet. Use Haxe: Create Solution first."));
		return;
	}
	ProjectSettingsEditor *project_settings = ProjectSettingsEditor::get_singleton();
	if (project_settings == nullptr) {
		return;
	}
	project_settings->popup_project_settings();
	libraries_panel->refresh();
	TabContainer *tabs = project_settings->get_tabs();
	if (tabs != nullptr) {
		tabs->set_current_tab(tabs->get_tab_idx_from_control(libraries_panel));
	}
}

Vector<HaxeEditorPlugin::Message> HaxeEditorPlugin::collect_diagnostics() const {
	Vector<Message> result;
	for (const String &path : HaxeProject::scan_sources()) {
		HaxeClassInfo info;
		if (HaxeProject::get_class_info(path, info) && info.valid) {
			continue;
		}
		Message message;
		message.path = normalize_path(path);
		message.line = info.class_line > 0 ? info.class_line : 1;
		message.text = info.error.is_empty() ? String("Invalid Haxe source.") : info.error;
		message.kind = MESSAGE_ERROR;
		result.push_back(message);
	}
	return result;
}

Vector<HaxeEditorPlugin::Message> HaxeEditorPlugin::collect_build_messages() const {
	return build_messages;
}

void HaxeEditorPlugin::_report_to_output(const Message &p_message) {
	EditorLog *log = EditorNode::get_log();
	if (log == nullptr) {
		return;
	}
	String text;
	if (p_message.path.is_empty()) {
		text = p_message.text.replace("[", "[lb]");
	} else {
		String location = (vformat("%s:%d", p_message.path, p_message.line)).replace("[", "[lb]");
		text = vformat("[url]%s[/url] - %s", location, p_message.text.replace("[", "[lb]"));
	}
	log->add_message(text, p_message.kind == MESSAGE_WARNING ? EditorLog::MSG_TYPE_WARNING : EditorLog::MSG_TYPE_ERROR);
}

void HaxeEditorPlugin::_show_status_error(const String &p_message) {
	build_panel->set_status_text(p_message);
	Message message;
	message.text = p_message;
	message.kind = MESSAGE_ERROR;
	build_messages.clear();
	build_messages.push_back(message);
	force_diagnostics_update = true;
	_refresh_messages();
	build_panel->make_visible();
}

void HaxeEditorPlugin::_build_started(const String &p_status) {
	_set_building(true);
	build_panel->set_status_text(p_status);
	build_panel->set_output_text(String());
	force_diagnostics_update = true;
	_refresh_messages();
	_update_build_log();
}

void HaxeEditorPlugin::_refresh_messages() {
	Vector<Message> updated;
	for (const Message &message : collect_build_messages()) {
		updated.push_back(message);
	}
	for (const Message &message : collect_diagnostics()) {
		updated.push_back(message);
	}

	HashSet<String> previous;
	for (const Message &message : messages) {
		previous.insert(vformat("%s|%d|%d|%s", message.path, message.line, message.column, message.text));
	}
	for (const Message &message : updated) {
		if (previous.has(vformat("%s|%d|%d|%s", message.path, message.line, message.column, message.text))) {
			continue;
		}
		_report_to_output(message);
	}

	bool changed = force_diagnostics_update || updated.size() != messages.size();
	if (!changed) {
		for (int i = 0; i < updated.size(); i++) {
			if (updated[i].path != messages[i].path || updated[i].line != messages[i].line || updated[i].column != messages[i].column || updated[i].text != messages[i].text || updated[i].kind != messages[i].kind) {
				changed = true;
				break;
			}
		}
	}
	if (changed) {
		Vector<HaxeBuildPanel::Diagnostic> panel_diagnostics;
		panel_diagnostics.reserve(updated.size());
		for (const Message &message : updated) {
			HaxeBuildPanel::Diagnostic diagnostic;
			diagnostic.path = message.path;
			diagnostic.line = message.line;
			diagnostic.column = message.column;
			diagnostic.text = message.text;
			diagnostic.severity = message.kind == MESSAGE_WARNING ? HaxeBuildPanel::SEVERITY_WARNING : (message.kind == MESSAGE_INFO ? HaxeBuildPanel::SEVERITY_INFO : HaxeBuildPanel::SEVERITY_ERROR);
			panel_diagnostics.push_back(diagnostic);
		}
		build_panel->set_diagnostics(panel_diagnostics);
	}
	force_diagnostics_update = false;
	messages = updated;
}

void HaxeEditorPlugin::_update_build_log() {
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	String text = language == nullptr ? String() : (language->is_building() ? language->get_build_output() : language->get_last_build_log());
	if (text.strip_edges().is_empty()) {
		text = TTR("No build output yet.");
	}
	build_panel->set_output_text(text);
}

void HaxeEditorPlugin::_update_status() {
	const bool has_solution = HaxeProject::has_solution();
	if (tool_submenu != nullptr) {
		const int index = tool_submenu->get_item_index(TOOL_MENU_CREATE_SOLUTION);
		if (has_solution && index >= 0) {
			tool_submenu->remove_item(index);
		} else if (!has_solution && index < 0) {
			tool_submenu->add_item(TTR("Create Solution"), TOOL_MENU_CREATE_SOLUTION);
		}
	}
	if (!has_solution) {
		build_panel->set_solution_available(false);
		build_panel->set_status_text(TTR("No Haxe solution in this project. Use Haxe: Create Solution to add one."));
		return;
	}
	build_panel->set_solution_available(true);
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	String text;
	if (toolchain_checked && !toolchain_problem.is_empty()) {
		text = vformat(TTR("Haxe toolchain problem: %s"), toolchain_problem);
	} else if (language != nullptr && !language->get_last_build_error().is_empty()) {
		text = vformat(TTR("Haxe build failed: %s"), language->get_last_build_error());
	} else {
		text = TTR("Haxe is ready.");
	}
	build_panel->set_status_text(text);
}

void HaxeEditorPlugin::_poll() {
	if (run_build_active) {
		return;
	}
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	if (language != nullptr && language->has_build_session()) {
		if (language->is_building()) {
			language->poll_build();
			if (language->is_building()) {
				_update_build_log();
				return;
			}
		}
		HaxeBuild::Result result = language->take_build_result();
		String error;
		const bool succeeded = _apply_build_result(result, error);
		_set_building(false);
		if (reload_build_active) {
			reload_build_active = false;
			if (succeeded) {
				language->reload_all_scripts();
			} else {
				reload_suppressed_stamp = HaxeBuild::current_stamp(false, true);
			}
		}
	}

	if (!run_build_active && HaxeProject::has_solution() && HaxeProject::reload_on_save()) {
		if (++reload_poll_counter >= 3) {
			reload_poll_counter = 0;
			if (language != nullptr && !language->has_build_session() && !HaxeProject::scan_sources().is_empty()) {
				if (HaxeBuild::is_build_required(false, true)) {
					const String stamp = HaxeBuild::current_stamp(false, true);
					if (stamp != reload_suppressed_stamp) {
						const String problem = HaxeBuild::check_toolchain();
						if (problem.is_empty() && language->start_build(false, true, false)) {
							reload_build_active = true;
							_build_started(TTR("Rebuilding the Haxe project after a source change..."));
						} else if (!problem.is_empty()) {
							reload_suppressed_stamp = stamp;
						}
					}
				}
			}
		}
	}

	if (HaxeProject::has_solution()) {
		_refresh_messages();
	}
	_update_build_log();
	_update_status();
}
