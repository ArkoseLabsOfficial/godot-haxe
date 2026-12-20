/**************************************************************************/
/*  asset_path_registry.h                                                 */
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
#include "core/templates/hash_map.h"
#include "core/templates/vector.h"

class AssetPathRegistry {
public:
	struct Entry {
		Vector<String> base_paths;
		bool writable = false;
		bool import = true;
	};

	static bool is_valid_name(const String &p_name);
	static bool is_reserved_name(const String &p_name);
	static bool is_editor_mode();
	static String preview_base(const String &p_name);
	static bool has_preview_folder(const String &p_name);
	static String localize_preview_path(const String &p_path);
	static Error register_path(const String &p_name, const Vector<String> &p_base_paths, bool p_writable = false, bool p_import = true);
	static Error register_path(const String &p_name, const String &p_base_path, bool p_writable = false, bool p_import = true);
	static bool unregister_path(const String &p_name);
	static void clear();
	static bool has_path(const String &p_name);
	static String get_path(const String &p_name);
	static Vector<String> get_paths(const String &p_name);
	static bool is_writable(const String &p_name);
	static bool is_import_enabled(const String &p_name);
	static Vector<String> get_path_names();

	static bool is_asset_path(const String &p_path);
	static String resolve(const String &p_path);
	static String localize(const String &p_absolute_path);
	static String to_asset_path(const String &p_path, const String &p_name);
};
