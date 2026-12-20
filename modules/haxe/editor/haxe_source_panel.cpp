/**************************************************************************/
/*  haxe_source_panel.cpp                                                 */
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

#include "haxe_source_panel.h"

#include "core/config/project_settings.h"
#include "core/object/callable_mp.h"
#include "scene/gui/box_container.h"
#include "scene/gui/button.h"
#include "scene/gui/file_dialog.h"
#include "scene/gui/item_list.h"
#include "scene/gui/label.h"

static String source_dir_display_path(const String &p_dir) {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (settings == nullptr) {
		return p_dir;
	}
	return settings->localize_path(p_dir);
}

HaxeSourcePanel::HaxeSourcePanel() {
	VBoxContainer *root = memnew(VBoxContainer);
	root->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	add_child(root);

	Label *intro = memnew(Label);
	intro->set_text(TTR("Source directories are passed to the compiler as class paths (-cp), one per directory — the same idea as <source path=\"...\"/> in a Lime project. Only .hx files under these directories are compiled and replaced with empty stubs in exported games; any other .hx file is exported unchanged."));
	intro->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	root->add_child(intro);

	list = memnew(ItemList);
	list->set_select_mode(ItemList::SELECT_SINGLE);
	list->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	list->connect("item_selected", callable_mp(this, &HaxeSourcePanel::_on_selection_changed));
	root->add_child(list);

	HBoxContainer *buttons = memnew(HBoxContainer);
	add_button = memnew(Button);
	add_button->set_text(TTR("Add Directory..."));
	add_button->set_tooltip_text(TTR("Add a directory whose .hx files are compiled as part of the project."));
	add_button->connect("pressed", callable_mp(this, &HaxeSourcePanel::_on_add_pressed));
	buttons->add_child(add_button);

	remove_button = memnew(Button);
	remove_button->set_text(TTR("Remove Selected"));
	remove_button->connect("pressed", callable_mp(this, &HaxeSourcePanel::_on_remove_pressed));
	buttons->add_child(remove_button);
	root->add_child(buttons);

	status = memnew(Label);
	status->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	root->add_child(status);

	directory_dialog = memnew(FileDialog);
	directory_dialog->set_file_mode(FileDialog::FILE_MODE_OPEN_DIR);
	directory_dialog->set_access(FileDialog::ACCESS_RESOURCES);
	directory_dialog->set_title(TTR("Select Haxe Source Directory"));
	directory_dialog->connect("dir_selected", callable_mp(this, &HaxeSourcePanel::_add_directory));
	add_child(directory_dialog);

	_refresh();
}

void HaxeSourcePanel::refresh() {
	_refresh();
}

void HaxeSourcePanel::_notification(int p_what) {
	if (p_what == NOTIFICATION_VISIBILITY_CHANGED && is_visible_in_tree()) {
		_refresh();
	}
}

void HaxeSourcePanel::_refresh() {
	if (list == nullptr) {
		return;
	}
	list->clear();
	for (const String &dir : HaxeProject::get_source_dirs()) {
		const int index = list->add_item(source_dir_display_path(dir));
		list->set_item_tooltip(index, dir);
	}
	_on_selection_changed();
}

void HaxeSourcePanel::_on_selection_changed() {
	if (remove_button == nullptr || list == nullptr) {
		return;
	}
	remove_button->set_disabled(list->get_selected_items().is_empty() || list->get_item_count() <= 1);
}

void HaxeSourcePanel::_on_add_pressed() {
	String start = "res://";
	const String source_dir = HaxeProject::get_source_dir();
	if (!source_dir.is_empty()) {
		const String localized = source_dir_display_path(source_dir);
		if (localized.begins_with("res://")) {
			start = localized;
		}
	}
	directory_dialog->set_current_dir(start);
	directory_dialog->popup_centered_ratio(0.6);
}

void HaxeSourcePanel::_add_directory(const String &p_directory) {
	String entry = p_directory.strip_edges();
	if (entry.is_empty()) {
		return;
	}
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (settings != nullptr) {
		entry = settings->localize_path(entry);
		if (entry.begins_with("res://")) {
			entry = entry.simplify_path();
		}
	}
	Vector<String> dirs;
	for (const String &dir : HaxeProject::get_source_dirs()) {
		dirs.push_back(source_dir_display_path(dir));
	}
	for (const String &dir : dirs) {
		if (dir == entry) {
			status->set_text(TTR("That directory is already a Haxe source directory."));
			return;
		}
	}
	dirs.push_back(entry);
	_save(dirs);
}

void HaxeSourcePanel::_on_remove_pressed() {
	if (list == nullptr) {
		return;
	}
	const Vector<int> selected = list->get_selected_items();
	if (selected.is_empty()) {
		return;
	}
	Vector<String> dirs;
	for (const String &dir : HaxeProject::get_source_dirs()) {
		dirs.push_back(source_dir_display_path(dir));
	}
	if (dirs.size() <= 1) {
		status->set_text(TTR("At least one Haxe source directory is required."));
		return;
	}
	dirs.remove_at(selected[0]);
	_save(dirs);
}

void HaxeSourcePanel::_save(const Vector<String> &p_directories) {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (settings == nullptr) {
		return;
	}
	PackedStringArray values;
	for (const String &dir : p_directories) {
		values.push_back(dir);
	}
	settings->set_setting(HaxeProject::SETTING_SOURCE_DIRS, values);
	settings->save();
	HaxeProject::invalidate();
	HaxeProject::invalidate_solution_cache();
	_refresh();
	if (status != nullptr) {
		status->set_text(TTR("Saved. The next build compiles the new source directories."));
	}
}
