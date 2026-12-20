/**************************************************************************/
/*  haxe_source.h                                                         */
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

#include "core/object/property_info.h"
#include "core/string/ustring.h"
#include "core/variant/variant.h"

struct HaxeArgumentInfo {
	String name;
	String type;
	bool optional = false;
};

struct HaxeFunctionInfo {
	String name;
	String doc;
	Vector<HaxeArgumentInfo> arguments;
	String return_type;
	int line = 0;
	bool is_static = false;
	bool is_signal = false;
	bool is_coroutine = false;
	MethodInfo to_method_info() const;
};

struct HaxeMemberInfo {
	String name;
	String doc;
	String type;
	String default_source;
	Variant default_value;
	int line = 0;
	bool exported = false;
	bool is_static = false;
	bool constant = false;
	String group;
	String subgroup;
	String node_path;
	String hint_string;
	PropertyHint hint = PROPERTY_HINT_NONE;
	PropertyInfo to_property_info() const;
};

struct HaxeSecondaryTypeInfo {
	String name;
	String base;
	int line = 0;
	bool is_abstract = false;
	Vector<HaxeMemberInfo> members;
	Vector<HaxeMemberInfo> variables;
	Vector<HaxeFunctionInfo> functions;
};

struct HaxeEnumInfo {
	String name;
	int line = 0;
	Vector<String> entries; // "NAME" or "NAME = value"
};

struct HaxeInnerClassInfo {
	String name; // Haxe type name in the stub module.
	String path; // Path inside the file: "Inner" or "Inner.Deep".
	String declared_base;
	int line = 0;
	Vector<HaxeEnumInfo> enums;
	Vector<HaxeMemberInfo> variables;
	Vector<HaxeFunctionInfo> functions;
};

struct HaxeClassInfo {
	bool valid = false;
	String error;
	String path;
	String package;
	String name;
	String base;
	String fq_name;
	String doc;
	int class_line = 0;
	bool is_tool = false;
	bool is_abstract = false;
	bool is_global_class = false;
	Vector<HaxeMemberInfo> members;
	Vector<HaxeMemberInfo> variables;
	Vector<HaxeFunctionInfo> functions;
	Vector<HaxeEnumInfo> enums;
	Vector<String> secondary_classes;
	Vector<HaxeSecondaryTypeInfo> secondary_types;
	Vector<HaxeInnerClassInfo> inner_classes; // GDScript inner classes only.
	MethodInfo to_signal_method_info(const HaxeFunctionInfo &p_function) const;
	const HaxeFunctionInfo *find_function(const String &p_name) const;
	const HaxeMemberInfo *find_member(const String &p_name) const;
	const HaxeMemberInfo *find_variable(const String &p_name) const;
};

Error parse_haxe_source(const String &p_source, const String &p_path, HaxeClassInfo &r_info);

bool haxe_module_find_type(const HaxeClassInfo &p_file_info, const String &p_fq_name, HaxeClassInfo &r_info);

Variant::Type haxe_type_to_variant(const String &p_type, String &r_class_name);
String variant_type_to_haxe(Variant::Type p_type);

String haxe_infer_initializer_type(const String &p_source);

Variant haxe_eval_literal(const String &p_source, bool &r_ok);
