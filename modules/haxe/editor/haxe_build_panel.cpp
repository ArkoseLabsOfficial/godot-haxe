/**************************************************************************/
/*  haxe_build_panel.cpp                                                  */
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

#include "haxe_build_panel.h"

#include "../haxe_project.h"

#include "core/input/input_enums.h"
#include "core/io/dir_access.h"
#include "core/io/resource_loader.h"
#include "core/object/callable_mp.h"
#include "core/os/os.h"
#include "core/templates/hash_map.h"
#include "editor/editor_interface.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/script/script_editor_plugin.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/rich_text_label.h"
#include "scene/gui/separator.h"
#include "scene/gui/tab_container.h"
#include "scene/gui/tree.h"
#include "scene/resources/font.h"
#include "servers/display/display_server.h"

HaxeBuildPanel::HaxeBuildPanel() {
	set_name(TTRC("Haxe"));
	set_title(TTR("Haxe"));
	set_icon_name("Haxe");
	set_default_slot(EditorDock::DOCK_SLOT_BOTTOM);
	set_available_layouts(EditorDock::DOCK_LAYOUT_HORIZONTAL | EditorDock::DOCK_LAYOUT_FLOATING);
	set_global(false);
	set_transient(true);

	tabs = memnew(TabContainer);
	add_child(tabs);

	HBoxContainer *tab_actions = memnew(HBoxContainer);
	tab_actions->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	tab_actions->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	tab_actions->set_alignment(BoxContainer::ALIGNMENT_END);
	tab_actions->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	tabs->get_tab_bar()->add_child(tab_actions);

	build_menu_button = memnew(MenuButton);
	build_menu_button->set_flat(true);
	build_menu_button->set_tooltip_text(TTR("Build"));
	tab_actions->add_child(build_menu_button);
	build_menu_button->get_popup()->connect("id_pressed", callable_mp(this, &HaxeBuildPanel::_build_menu_option_pressed));
	_rebuild_build_menu();

	open_logs_button = memnew(Button);
	open_logs_button->set_flat(true);
	open_logs_button->set_tooltip_text(TTR("Show Build Folder in File Manager"));
	open_logs_button->connect("pressed", callable_mp(this, &HaxeBuildPanel::_open_logs_folder_pressed));
	tab_actions->add_child(open_logs_button);

	problems_view = memnew(HBoxContainer);
	problems_view->set_name("Problems");
	tabs->add_child(problems_view);

	VBoxContainer *problems_left = memnew(VBoxContainer);
	problems_left->set_custom_minimum_size(Size2(0, 180 * EDSCALE));
	problems_left->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	problems_left->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	problems_view->add_child(problems_left);

	problems_tree = memnew(Tree);
	problems_tree->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	problems_tree->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	problems_tree->set_allow_rmb_select(true);
	problems_tree->set_hide_root(true);
	problems_tree->connect("item_activated", callable_mp(this, &HaxeBuildPanel::_problem_activated));
	problems_tree->connect("item_mouse_selected", callable_mp(this, &HaxeBuildPanel::_problem_mouse_selected));
	problems_left->add_child(problems_tree);

	problems_context_menu = memnew(PopupMenu);
	problems_context_menu->connect("id_pressed", callable_mp(this, &HaxeBuildPanel::_context_menu_option_pressed));
	problems_tree->add_child(problems_context_menu);

	search_box = memnew(LineEdit);
	search_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	search_box->set_placeholder(TTR("Filter Problems"));
	search_box->set_clear_button_enabled(true);
	search_box->connect("text_changed", callable_mp(this, &HaxeBuildPanel::_search_changed));
	problems_left->add_child(search_box);

	VBoxContainer *problems_right = memnew(VBoxContainer);
	problems_view->add_child(problems_right);

	HBoxContainer *problems_tools = memnew(HBoxContainer);
	problems_tools->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	problems_right->add_child(problems_tools);

	problems_clear_button = memnew(Button);
	problems_clear_button->set_theme_type_variation("FlatButton");
	problems_clear_button->set_focus_mode(Control::FOCUS_NONE);
	problems_clear_button->set_shortcut(ED_SHORTCUT("editor/clear_output", TTRC("Clear Output"), KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::ALT | Key::K));
	problems_clear_button->set_shortcut_context(this);
	problems_clear_button->connect("pressed", callable_mp(this, &HaxeBuildPanel::_clear_problems));
	problems_tools->add_child(problems_clear_button);

	problems_copy_button = memnew(Button);
	problems_copy_button->set_theme_type_variation("FlatButton");
	problems_copy_button->set_focus_mode(Control::FOCUS_NONE);
	problems_copy_button->set_shortcut(ED_SHORTCUT("editor/copy_output", TTRC("Copy Selection"), KeyModifierMask::CMD_OR_CTRL | Key::C));
	problems_copy_button->set_shortcut_context(this);
	problems_copy_button->connect("pressed", callable_mp(this, &HaxeBuildPanel::_copy_problems));
	problems_tools->add_child(problems_copy_button);

	HBoxContainer *problems_tools2 = memnew(HBoxContainer);
	problems_tools2->set_h_size_flags(Control::SIZE_SHRINK_CENTER);
	problems_right->add_child(problems_tools2);

	toggle_layout_button = memnew(Button);
	toggle_layout_button->set_flat(true);
	toggle_layout_button->set_focus_mode(Control::FOCUS_NONE);
	toggle_layout_button->set_toggle_mode(true);
	toggle_layout_button->set_pressed(list_layout);
	toggle_layout_button->add_theme_color_override("icon_pressed_color", Color(1, 1, 1, 1));
	toggle_layout_button->connect("toggled", callable_mp(this, &HaxeBuildPanel::_toggle_layout_pressed));
	problems_tools2->add_child(toggle_layout_button);

	show_search_button = memnew(Button);
	show_search_button->set_theme_type_variation("FlatButton");
	show_search_button->set_focus_mode(Control::FOCUS_NONE);
	show_search_button->set_toggle_mode(true);
	show_search_button->set_pressed(true);
	show_search_button->set_shortcut(ED_SHORTCUT("editor/open_search", TTRC("Focus Search/Filter Bar"), KeyModifierMask::CMD_OR_CTRL | Key::F));
	show_search_button->set_shortcut_context(this);
	show_search_button->connect("toggled", callable_mp(this, &HaxeBuildPanel::_toggle_search_pressed));
	problems_tools2->add_child(show_search_button);

	problems_right->add_child(memnew(HSeparator));

	const auto create_filter = [this, problems_right](ProblemsFilter &r_filter, const String &p_tooltip) {
		r_filter.button = memnew(Button);
		r_filter.button->set_toggle_mode(true);
		r_filter.button->set_pressed(true);
		r_filter.button->set_text("0");
		r_filter.button->set_focus_mode(Control::FOCUS_NONE);
		r_filter.button->set_theme_type_variation("EditorLogFilterButton");
		r_filter.button->set_tooltip_text(p_tooltip);
		r_filter.button->connect("toggled", callable_mp(this, &HaxeBuildPanel::_filter_toggled));
		problems_right->add_child(r_filter.button);
	};
	create_filter(info_filter, TTR("Toggle visibility of info diagnostics."));
	create_filter(error_filter, TTR("Toggle visibility of errors."));
	create_filter(warning_filter, TTR("Toggle visibility of warnings."));

	output_view = memnew(HBoxContainer);
	output_view->set_name("Output");
	tabs->add_child(output_view);

	VBoxContainer *output_left = memnew(VBoxContainer);
	output_left->set_custom_minimum_size(Size2(0, 180 * EDSCALE));
	output_left->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	output_left->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	output_view->add_child(output_left);

	output_log = memnew(RichTextLabel);
	output_log->set_use_bbcode(true);
	output_log->set_scroll_follow(true);
	output_log->set_selection_enabled(true);
	output_log->set_context_menu_enabled(true);
	output_log->set_focus_mode(Control::FOCUS_CLICK);
	output_log->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	output_log->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	output_log->set_deselect_on_focus_loss_enabled(false);
	output_left->add_child(output_log);

	VBoxContainer *output_right = memnew(VBoxContainer);
	output_view->add_child(output_right);

	HBoxContainer *output_tools = memnew(HBoxContainer);
	output_tools->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	output_right->add_child(output_tools);

	output_clear_button = memnew(Button);
	output_clear_button->set_theme_type_variation("FlatButton");
	output_clear_button->set_focus_mode(Control::FOCUS_NONE);
	output_clear_button->set_shortcut(ED_SHORTCUT("editor/clear_output", TTRC("Clear Output"), KeyModifierMask::CMD_OR_CTRL | KeyModifierMask::ALT | Key::K));
	output_clear_button->set_shortcut_context(this);
	output_clear_button->connect("pressed", callable_mp(this, &HaxeBuildPanel::_clear_output_pressed));
	output_tools->add_child(output_clear_button);

	output_copy_button = memnew(Button);
	output_copy_button->set_theme_type_variation("FlatButton");
	output_copy_button->set_focus_mode(Control::FOCUS_NONE);
	output_copy_button->set_shortcut(ED_SHORTCUT("editor/copy_output", TTRC("Copy Selection"), KeyModifierMask::CMD_OR_CTRL | Key::C));
	output_copy_button->set_shortcut_context(this);
	output_copy_button->connect("pressed", callable_mp(this, &HaxeBuildPanel::_copy_output_pressed));
	output_tools->add_child(output_copy_button);

	tabs->set_tab_title(0, TTR("Problems"));
	tabs->set_tab_title(1, TTR("Output"));
}

void HaxeBuildPanel::set_callbacks(const Callable &p_build, const Callable &p_rebuild, const Callable &p_create_solution, const Callable &p_libraries) {
	build_callback = p_build;
	rebuild_callback = p_rebuild;
	create_solution_callback = p_create_solution;
	libraries_callback = p_libraries;
}

void HaxeBuildPanel::set_building(bool p_building) {
	building = p_building;
	if (build_menu_button != nullptr) {
		build_menu_button->set_disabled(p_building);
	}
	_update_dock_icon();
}

void HaxeBuildPanel::_rebuild_build_menu() {
	if (build_menu_button == nullptr) {
		return;
	}
	PopupMenu *menu = build_menu_button->get_popup();
	menu->clear();
	menu->add_item(TTR("Build Project"), MENU_BUILD_PROJECT);
	menu->set_item_disabled(menu->get_item_count() - 1, !solution_available);
	menu->add_item(TTR("Rebuild Project"), MENU_REBUILD_PROJECT);
	menu->set_item_disabled(menu->get_item_count() - 1, !solution_available);
	menu->add_separator();
	if (!solution_available) {
		menu->add_item(TTR("Create Solution"), MENU_CREATE_SOLUTION);
	}
	menu->add_item(TTR("Libraries..."), MENU_LIBRARIES);
	menu->set_item_disabled(menu->get_item_count() - 1, !solution_available);
}

void HaxeBuildPanel::set_solution_available(bool p_available) {
	if (solution_available == p_available) {
		return;
	}
	solution_available = p_available;
	_rebuild_build_menu();
}

void HaxeBuildPanel::set_status_text(const String &p_text) {
	status_text = p_text;
	if (build_menu_button != nullptr) {
		String tooltip = TTR("Build");
		if (!p_text.is_empty()) {
			tooltip += "\n" + p_text;
		}
		build_menu_button->set_tooltip_text(tooltip);
	}
}

void HaxeBuildPanel::set_output_text(const String &p_text) {
	if (output_log == nullptr || p_text == output_text) {
		return;
	}
	output_text = p_text;
	output_log->clear();
	output_log->add_text(p_text);
}

void HaxeBuildPanel::set_diagnostics(const Vector<Diagnostic> &p_diagnostics) {
	diagnostics = p_diagnostics;
	_update_problems_view();
}

void HaxeBuildPanel::_build_menu_option_pressed(int p_option) {
	switch (p_option) {
		case MENU_BUILD_PROJECT:
			if (build_callback.is_valid()) {
				build_callback.call();
			}
			break;
		case MENU_REBUILD_PROJECT:
			if (rebuild_callback.is_valid()) {
				rebuild_callback.call();
			}
			break;
		case MENU_CREATE_SOLUTION:
			if (create_solution_callback.is_valid()) {
				create_solution_callback.call();
			}
			break;
		case MENU_LIBRARIES:
			if (libraries_callback.is_valid()) {
				libraries_callback.call();
			}
			break;
	}
}

void HaxeBuildPanel::_open_logs_folder_pressed() {
	const String dir = HaxeProject::get_build_dir();
	DirAccess::make_dir_recursive_absolute(dir);
	OS::get_singleton()->shell_show_in_file_manager(dir, true);
}

void HaxeBuildPanel::_clear_output_pressed() {
	if (output_log != nullptr) {
		output_log->clear();
	}
	output_text.clear();
}

void HaxeBuildPanel::_copy_output_pressed() {
	if (output_log == nullptr) {
		return;
	}
	String text = output_log->get_selected_text();
	if (text.is_empty()) {
		text = output_log->get_parsed_text();
	}
	if (!text.is_empty()) {
		DisplayServer::get_singleton()->clipboard_set(text);
	}
}

void HaxeBuildPanel::_search_changed(const String &p_text) {
	(void)p_text;
	_update_problems_view();
}

void HaxeBuildPanel::_filter_toggled(bool p_pressed) {
	(void)p_pressed;
	_update_problems_view();
}

void HaxeBuildPanel::_toggle_layout_pressed(bool p_pressed) {
	list_layout = p_pressed;
	_update_theme();
	_update_problems_view();
}

void HaxeBuildPanel::_toggle_search_pressed(bool p_pressed) {
	if (search_box == nullptr) {
		return;
	}
	search_box->set_visible(p_pressed);
	if (p_pressed) {
		search_box->grab_focus();
	}
}

void HaxeBuildPanel::_problem_activated() {
	if (problems_tree == nullptr) {
		return;
	}
	TreeItem *selected = problems_tree->get_selected();
	if (selected == nullptr) {
		return;
	}
	const int index = (int)selected->get_metadata(0);
	if (index < 0 || index >= diagnostics.size()) {
		return;
	}
	const Diagnostic &diagnostic = diagnostics[index];
	if (diagnostic.path.is_empty() || !ResourceLoader::exists(diagnostic.path)) {
		return;
	}
	Ref<Resource> resource = ResourceLoader::load(diagnostic.path);
	if (resource.is_valid() && ScriptEditor::get_singleton() != nullptr) {
		ScriptEditor::get_singleton()->edit(resource, diagnostic.line - 1, diagnostic.column - 1);
		if (EditorInterface::get_singleton() != nullptr) {
			EditorInterface::get_singleton()->set_main_screen_editor("Script");
		}
	}
}

void HaxeBuildPanel::_problem_mouse_selected(const Vector2 &p_pos, MouseButton p_button) {
	if (p_button != MouseButton::RIGHT || problems_context_menu == nullptr) {
		return;
	}
	problems_context_menu->clear();
	if (problems_tree->get_selected() != nullptr) {
		problems_context_menu->add_icon_item(get_editor_theme_icon(SNAME("ActionCopy")), TTR("Copy Error"), 0);
	}
	if (problems_context_menu->get_item_count() > 0) {
		problems_context_menu->popup(Rect2i(Vector2i(problems_tree->get_screen_position() + p_pos), Size2i()));
	}
}

void HaxeBuildPanel::_context_menu_option_pressed(int p_option) {
	if (p_option == 0) {
		_copy_problems();
	}
}

void HaxeBuildPanel::_copy_problems() {
	if (problems_tree == nullptr) {
		return;
	}
	String text;
	TreeItem *selected = problems_tree->get_next_selected(nullptr);
	while (selected != nullptr) {
		const int index = (int)selected->get_metadata(0);
		if (index >= 0 && index < diagnostics.size()) {
			const Diagnostic &diagnostic = diagnostics[index];
			if (!diagnostic.path.is_empty()) {
				text += vformat("%s %s(%d,%d)\n", diagnostic.text, diagnostic.path, diagnostic.line, diagnostic.column);
			} else {
				text += diagnostic.text + "\n";
			}
		}
		selected = problems_tree->get_next_selected(selected);
	}
	if (!text.is_empty()) {
		DisplayServer::get_singleton()->clipboard_set(text);
	}
}

void HaxeBuildPanel::_clear_problems() {
	diagnostics.clear();
	_update_problems_view();
}

bool HaxeBuildPanel::_should_display_diagnostic(const Diagnostic &p_diagnostic) const {
	const bool active = p_diagnostic.severity == SEVERITY_INFO ? info_filter.button->is_pressed() : (p_diagnostic.severity == SEVERITY_WARNING ? warning_filter.button->is_pressed() : error_filter.button->is_pressed());
	if (!active) {
		return false;
	}
	if (search_box == nullptr) {
		return true;
	}
	const String search = search_box->get_text();
	if (search.is_empty()) {
		return true;
	}
	const String lower_search = search.to_lower();
	return p_diagnostic.text.to_lower().contains(lower_search) || p_diagnostic.path.to_lower().contains(lower_search);
}

void HaxeBuildPanel::_update_problems_view() {
	if (tabs == nullptr || problems_view == nullptr) {
		return;
	}
	_update_filter_counts();
	if (list_layout) {
		_update_problems_list();
	} else {
		_update_problems_tree();
	}
	const int count = diagnostics.size();
	tabs->set_tab_title(0, count == 0 ? TTR("Problems") : vformat(TTR("Problems (%d)"), count));
	_update_dock_icon();
}

void HaxeBuildPanel::_update_filter_counts() {
	info_filter.count = 0;
	error_filter.count = 0;
	warning_filter.count = 0;
	for (const Diagnostic &diagnostic : diagnostics) {
		if (diagnostic.severity == SEVERITY_INFO) {
			info_filter.count++;
		} else if (diagnostic.severity == SEVERITY_WARNING) {
			warning_filter.count++;
		} else {
			error_filter.count++;
		}
	}
	info_filter.button->set_text(itos(info_filter.count));
	error_filter.button->set_text(itos(error_filter.count));
	warning_filter.button->set_text(itos(warning_filter.count));
}

void HaxeBuildPanel::_create_problem_item(TreeItem *p_parent, const Diagnostic &p_diagnostic, int p_index, bool p_include_file) {
	TreeItem *item = problems_tree->create_item(p_parent);
	item->set_metadata(0, p_index);

	String text = p_diagnostic.text.get_slice("\n", 0);
	String tooltip = vformat(TTR("Message: %s"), p_diagnostic.text);
	const String type = p_diagnostic.severity == SEVERITY_WARNING ? TTR("warning") : (p_diagnostic.severity == SEVERITY_INFO ? TTR("info") : TTR("error"));
	tooltip += "\n" + vformat(TTR("Type: %s"), type);
	if (!p_diagnostic.path.is_empty()) {
		text += " ";
		if (p_include_file) {
			text += p_diagnostic.path;
		}
		text += vformat("(%d,%d)", p_diagnostic.line, p_diagnostic.column);
		tooltip += "\n" + vformat(TTR("File: %s"), p_diagnostic.path);
		tooltip += "\n" + vformat(TTR("Line: %d"), p_diagnostic.line);
		tooltip += "\n" + vformat(TTR("Column: %d"), p_diagnostic.column);
	}

	item->set_text(0, text);
	item->set_tooltip_text(0, tooltip);
	if (p_diagnostic.severity == SEVERITY_WARNING) {
		item->set_icon(0, get_editor_theme_icon(SNAME("Warning")));
		item->set_custom_color(0, get_theme_color(SNAME("warning_color"), EditorStringName(Editor)));
	} else if (p_diagnostic.severity == SEVERITY_ERROR) {
		item->set_icon(0, get_editor_theme_icon(SNAME("Error")));
		item->set_custom_color(0, get_theme_color(SNAME("error_color"), EditorStringName(Editor)));
	}
}

void HaxeBuildPanel::_update_problems_list() {
	problems_tree->clear();
	TreeItem *root = problems_tree->create_item();
	for (int i = 0; i < diagnostics.size(); i++) {
		if (!_should_display_diagnostic(diagnostics[i])) {
			continue;
		}
		_create_problem_item(root, diagnostics[i], i, true);
	}
}

void HaxeBuildPanel::_update_problems_tree() {
	problems_tree->clear();
	TreeItem *root = problems_tree->create_item();

	Vector<String> file_order;
	HashMap<String, Vector<int>> groups;
	for (int i = 0; i < diagnostics.size(); i++) {
		const String &path = diagnostics[i].path;
		if (!groups.has(path)) {
			file_order.push_back(path);
			groups[path] = Vector<int>();
		}
		groups[path].push_back(i);
	}

	for (const String &file : file_order) {
		const Vector<int> &indices = groups[file];
		int visible_count = 0;
		for (int index : indices) {
			if (_should_display_diagnostic(diagnostics[index])) {
				visible_count++;
			}
		}
		if (visible_count == 0) {
			continue;
		}
		TreeItem *file_item = problems_tree->create_item(root);
		const String display_file = file.is_empty() ? TTR("Unknown file") : file;
		file_item->set_text(0, vformat(TTR("%s (%d issues)"), display_file, visible_count));
		file_item->set_selectable(0, false);
		for (int index : indices) {
			if (_should_display_diagnostic(diagnostics[index])) {
				_create_problem_item(file_item, diagnostics[index], index, false);
			}
		}
	}
}

void HaxeBuildPanel::_update_dock_icon() {
	Ref<Texture2D> icon;
	if (building) {
		icon = get_editor_theme_icon(SNAME("Stop"));
	} else {
		int warnings = 0;
		int errors = 0;
		for (const Diagnostic &diagnostic : diagnostics) {
			if (diagnostic.severity == SEVERITY_WARNING) {
				warnings++;
			} else if (diagnostic.severity == SEVERITY_ERROR) {
				errors++;
			}
		}
		if (warnings > 0 && errors > 0) {
			icon = get_editor_theme_icon(SNAME("ErrorWarning"));
		} else if (errors > 0) {
			icon = get_editor_theme_icon(SNAME("Error"));
		} else if (warnings > 0) {
			icon = get_editor_theme_icon(SNAME("Warning"));
		}
	}
	set_dock_icon(icon);
	set_force_show_icon(icon.is_valid());
}

void HaxeBuildPanel::_update_margins() {
	EditorNode *editor_node = EditorNode::get_singleton();
	if (editor_node == nullptr) {
		return;
	}
	const Ref<Theme> theme = editor_node->get_editor_theme();
	if (theme.is_null()) {
		return;
	}
	const Ref<StyleBox> bottom_panel_style = theme->get_stylebox(SNAME("BottomPanel"), EditorStringName(EditorStyles));
	if (bottom_panel_style.is_valid()) {
		const int top = -bottom_panel_style->get_margin(SIDE_TOP);
		const int left = -bottom_panel_style->get_margin(SIDE_LEFT);
		const int right = -bottom_panel_style->get_margin(SIDE_RIGHT);
		const int bottom = -bottom_panel_style->get_margin(SIDE_BOTTOM);
		if (has_theme_constant_override("margin_top") && get_theme_constant("margin_top") == top &&
				has_theme_constant_override("margin_left") && get_theme_constant("margin_left") == left &&
				has_theme_constant_override("margin_right") && get_theme_constant("margin_right") == right &&
				has_theme_constant_override("margin_bottom") && get_theme_constant("margin_bottom") == bottom) {
			return;
		}
		begin_bulk_theme_override();
		add_theme_constant_override("margin_top", top);
		add_theme_constant_override("margin_left", left);
		add_theme_constant_override("margin_right", right);
		add_theme_constant_override("margin_bottom", bottom);
		end_bulk_theme_override();
	}
}

void HaxeBuildPanel::_update_theme() {
	if (build_menu_button != nullptr) {
		build_menu_button->set_button_icon(get_editor_theme_icon(SNAME("Haxe")));
		open_logs_button->set_button_icon(get_editor_theme_icon(SNAME("Filesystem")));
	}
	if (problems_clear_button != nullptr) {
		problems_clear_button->set_button_icon(get_editor_theme_icon(SNAME("Clear")));
		problems_copy_button->set_button_icon(get_editor_theme_icon(SNAME("ActionCopy")));
		toggle_layout_button->set_button_icon(get_editor_theme_icon(list_layout ? SNAME("FileList") : SNAME("FileTree")));
		toggle_layout_button->set_tooltip_text(list_layout ? TTR("View as a Tree") : TTR("View as a List"));
		show_search_button->set_button_icon(get_editor_theme_icon(SNAME("Search")));
		search_box->set_right_icon(get_editor_theme_icon(SNAME("Search")));
		info_filter.button->set_button_icon(get_editor_theme_icon(SNAME("Popup")));
		error_filter.button->set_button_icon(get_editor_theme_icon(SNAME("StatusError")));
		warning_filter.button->set_button_icon(get_editor_theme_icon(SNAME("StatusWarning")));
	}
	if (output_log != nullptr) {
		const Ref<Font> normal_font = get_theme_font(SNAME("output_source"), EditorStringName(EditorFonts));
		if (normal_font.is_valid()) {
			output_log->add_theme_font_override("normal_font", normal_font);
		}
		const Ref<Font> bold_font = get_theme_font(SNAME("output_source_bold"), EditorStringName(EditorFonts));
		if (bold_font.is_valid()) {
			output_log->add_theme_font_override("bold_font", bold_font);
		}
		const Ref<Font> italics_font = get_theme_font(SNAME("output_source_italic"), EditorStringName(EditorFonts));
		if (italics_font.is_valid()) {
			output_log->add_theme_font_override("italics_font", italics_font);
		}
		const Ref<Font> bold_italics_font = get_theme_font(SNAME("output_source_bold_italic"), EditorStringName(EditorFonts));
		if (bold_italics_font.is_valid()) {
			output_log->add_theme_font_override("bold_italics_font", bold_italics_font);
		}
		const Ref<Font> mono_font = get_theme_font(SNAME("output_source_mono"), EditorStringName(EditorFonts));
		if (mono_font.is_valid()) {
			output_log->add_theme_font_override("mono_font", mono_font);
		}
		output_log->add_theme_constant_override("text_highlight_h_padding", 0);
		output_log->add_theme_constant_override("text_highlight_v_padding", 0);
		const int font_size = get_theme_font_size(SNAME("output_source_size"), EditorStringName(EditorFonts));
		output_log->add_theme_font_size_override("normal_font_size", font_size);
		output_log->add_theme_font_size_override("bold_font_size", font_size);
		output_log->add_theme_font_size_override("italics_font_size", font_size);
		output_log->add_theme_font_size_override("mono_font_size", font_size);
	}
	if (output_clear_button != nullptr) {
		output_clear_button->set_button_icon(get_editor_theme_icon(SNAME("Clear")));
		output_copy_button->set_button_icon(get_editor_theme_icon(SNAME("ActionCopy")));
	}
}

void HaxeBuildPanel::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_update_margins();
			_update_theme();
			_update_problems_view();
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_update_margins();
			_update_theme();
			_update_problems_view();
		} break;
	}
}
