/**************************************************************************/
/*  haxe_gdscript.h                                                       */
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

#include "core/object/script_language.h"
#include "core/os/mutex.h"
#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/vector.h"

Error parse_gdscript_source(const String &p_source, const String &p_path, HaxeClassInfo &r_info);

struct HaxeGDScriptEntry {
	String name;
	String path;
	String declared_base;
	String native_base;
	String stub_base;
};

class HaxeGDScriptLibrary {
	static HaxeGDScriptLibrary *singleton;

	mutable Mutex mutex;
	String signature;
	HashMap<String, HaxeGDScriptEntry> entries;
	Vector<String> names;
	HashMap<uint64_t, String> inner_class_names;
	HashMap<String, HaxeClassInfo> inner_types;
	bool inner_types_built = false;

	void build_inner_types();

	void index();
	bool resolve_entry(const String &p_name, HaxeGDScriptEntry &r_entry) const;
	void collect_declared_names(const String &p_name, HashSet<String> &r_names) const;

public:
	static HaxeGDScriptLibrary *get_singleton();

	bool ensure_indexed();

	bool has_type(const String &p_name);
	bool get_type_info(const String &p_name, HaxeClassInfo &r_info);
	bool get_entry(const String &p_name, HaxeGDScriptEntry &r_entry);
	const Vector<String> &get_type_names();

	String get_inner_class_name(const Ref<Script> &p_script);

	bool get_inner_type_info(const String &p_name, HaxeClassInfo &r_info);

	Error generate_stubs(const String &p_dir, String &r_error);

	void invalidate();
};

String generate_gdscript_stub(const HaxeGDScriptEntry &p_entry, const HaxeClassInfo &p_info, const HashSet<String> &p_reserved);
