/**************************************************************************/
/*  haxe_stdlib.h                                                         */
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
#include "core/templates/hash_set.h"
#include "core/templates/vector.h"

class HaxeStdLibrary {
	static HaxeStdLibrary *singleton;

	mutable Mutex mutex;
	bool indexed = false;
	String std_dir;
	String error;
	HashMap<String, String> file_of_type;
	HashSet<String> top_level_types;
	HashMap<String, String> short_types;
	HashSet<String> ambiguous_short_types;
	Vector<String> type_names;
	HashSet<String> packages;
	HashMap<String, HaxeClassInfo> parsed;

	void index();
	void add_type(const String &p_fq_name, const String &p_path, bool p_top_level);
	bool parse_file(const String &p_fq_name, HaxeClassInfo &r_info);

public:
	static HaxeStdLibrary *get_singleton();

	bool ensure_indexed();
	String get_error() const;
	String get_std_dir() const;

	bool has_type(const String &p_name) const;
	bool resolve_short_name(const String &p_short_name, String &r_fq_name);
	const Vector<String> &get_type_names() const;

	bool get_type_info(const String &p_name, HaxeClassInfo &r_info);

	Vector<String> get_package_types(const String &p_package);
	Vector<String> get_subpackages(const String &p_package);

	void invalidate();
};
