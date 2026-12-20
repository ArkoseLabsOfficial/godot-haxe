/**************************************************************************/
/*  haxe_editor_plugin.h                                                  */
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

#include "../haxe_build.h"

#include "core/templates/vector.h"
#include "editor/debugger/editor_debugger_plugin.h"
#include "editor/plugins/editor_plugin.h"

class HaxeBuildPanel;
class HaxeLibrariesPanel;
class HaxeSourcePanel;
class PopupMenu;
class Timer;

class HaxeAssetLibraryDebuggerPlugin : public EditorDebuggerPlugin {
	GDCLASS(HaxeAssetLibraryDebuggerPlugin, EditorDebuggerPlugin);

protected:
	static void _bind_methods() {}

public:
	bool has_capture(const String &p_capture) const override;
	bool capture(const String &p_message, const Array &p_data, int p_session) override;

	static bool apply_capture(const String &p_message, const Array &p_data);
};

class HaxeEditorPlugin : public EditorPlugin {
	GDCLASS(HaxeEditorPlugin, EditorPlugin);

	enum MessageKind {
		MESSAGE_ERROR,
		MESSAGE_WARNING,
		MESSAGE_INFO,
	};

	enum ToolMenuId {
		TOOL_MENU_CREATE_SOLUTION,
		TOOL_MENU_BUILD,
		TOOL_MENU_REBUILD,
		TOOL_MENU_LIBRARIES,
	};

	struct Message {
		String path;
		int line = 1;
		int column = 1;
		String text;
		MessageKind kind = MESSAGE_ERROR;
	};

	HaxeBuildPanel *build_panel = nullptr;
	HaxeLibrariesPanel *libraries_panel = nullptr;
	HaxeSourcePanel *source_panel = nullptr;
	bool libraries_panel_added = false;
	bool source_panel_added = false;
	Ref<HaxeAssetLibraryDebuggerPlugin> asset_library_debugger;
	PopupMenu *tool_submenu = nullptr;
	Timer *poll_timer = nullptr;

	Vector<Message> build_messages;
	Vector<Message> messages;
	bool toolchain_checked = false;
	String toolchain_problem;
	bool force_diagnostics_update = false;
	bool run_build_active = false;

	bool reload_build_active = false;
	String reload_suppressed_stamp;
	int reload_poll_counter = 0;

	bool _apply_build_result(const HaxeBuild::Result &p_result, String &r_error);
	void _set_building(bool p_building);
	void _build(bool p_force);
	void _tool_menu_pressed(int p_id);
	void _create_solution();
	void _add_libraries_tab();
	void _add_source_tab();
	void _open_libraries();
	void _poll();
	void _refresh_messages();
	void _report_to_output(const Message &p_message);
	void _show_status_error(const String &p_message);
	void _build_started(const String &p_status);
	void _update_build_log();
	void _update_status();
	Vector<Message> collect_diagnostics() const;
	Vector<Message> collect_build_messages() const;

protected:
	static void _bind_methods() {}

public:
	HaxeEditorPlugin();
	~HaxeEditorPlugin();

	void _notification(int p_what);
	String get_plugin_name() const override;

	bool build() override;

	static bool build_solutions();
};
