/**************************************************************************/
/*  haxe_build_panel.h                                                    */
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

#include "core/string/ustring.h"
#include "core/templates/vector.h"
#include "core/variant/callable.h"
#include "editor/docks/editor_dock.h"

class Button;
class HBoxContainer;
class LineEdit;
class MenuButton;
class PopupMenu;
class RichTextLabel;
class TabContainer;
class Tree;
class TreeItem;

class HaxeBuildPanel : public EditorDock {
	GDCLASS(HaxeBuildPanel, EditorDock);

public:
	enum Severity {
		SEVERITY_ERROR,
		SEVERITY_WARNING,
		SEVERITY_INFO,
	};

	struct Diagnostic {
		String path;
		int line = 1;
		int column = 1;
		String text;
		Severity severity = SEVERITY_ERROR;
	};

private:
	enum BuildMenuOption {
		MENU_BUILD_PROJECT,
		MENU_REBUILD_PROJECT,
		MENU_CREATE_SOLUTION,
		MENU_LIBRARIES,
	};

	struct ProblemsFilter {
		Button *button = nullptr;
		int count = 0;
	};

	Callable build_callback;
	Callable rebuild_callback;
	Callable create_solution_callback;
	Callable libraries_callback;

	TabContainer *tabs = nullptr;
	MenuButton *build_menu_button = nullptr;
	Button *open_logs_button = nullptr;

	HBoxContainer *problems_view = nullptr;
	Tree *problems_tree = nullptr;
	PopupMenu *problems_context_menu = nullptr;
	LineEdit *search_box = nullptr;
	Button *problems_clear_button = nullptr;
	Button *problems_copy_button = nullptr;
	Button *toggle_layout_button = nullptr;
	Button *show_search_button = nullptr;
	ProblemsFilter info_filter;
	ProblemsFilter error_filter;
	ProblemsFilter warning_filter;

	Vector<Diagnostic> diagnostics;
	bool list_layout = false;
	bool building = false;
	bool solution_available = false;
	String status_text;

	HBoxContainer *output_view = nullptr;
	RichTextLabel *output_log = nullptr;
	Button *output_clear_button = nullptr;
	Button *output_copy_button = nullptr;
	String output_text;

	void _rebuild_build_menu();
	void _build_menu_option_pressed(int p_option);
	void _open_logs_folder_pressed();
	void _clear_output_pressed();
	void _copy_output_pressed();

	void _search_changed(const String &p_text);
	void _filter_toggled(bool p_pressed);
	void _toggle_layout_pressed(bool p_pressed);
	void _toggle_search_pressed(bool p_pressed);
	void _problem_activated();
	void _problem_mouse_selected(const Vector2 &p_pos, MouseButton p_button);
	void _context_menu_option_pressed(int p_option);
	void _copy_problems();
	void _clear_problems();

	bool _should_display_diagnostic(const Diagnostic &p_diagnostic) const;
	void _update_problems_view();
	void _update_problems_tree();
	void _update_problems_list();
	void _update_filter_counts();
	void _create_problem_item(TreeItem *p_parent, const Diagnostic &p_diagnostic, int p_index, bool p_include_file);
	void _update_dock_icon();
	void _update_margins();
	void _update_theme();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
	HaxeBuildPanel();

	void set_callbacks(const Callable &p_build, const Callable &p_rebuild, const Callable &p_create_solution, const Callable &p_libraries);
	void set_building(bool p_building);
	void set_solution_available(bool p_available);
	void set_diagnostics(const Vector<Diagnostic> &p_diagnostics);
	void set_output_text(const String &p_text);
	void set_status_text(const String &p_text);
	String get_status_text() const { return status_text; }
};
