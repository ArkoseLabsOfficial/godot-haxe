/**************************************************************************/
/*  test_haxe_utils.h                                                     */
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

#include "core/templates/hash_set.h"
#include "core/variant/variant.h"

namespace TestHaxe {

String make_scratch_dir();

String write_source(const String &p_dir, const String &p_name, const String &p_contents);

void remove_scratch_dir(const String &p_dir);

class SourceDirScope {
public:
	explicit SourceDirScope(const String &p_dir);
	~SourceDirScope();

private:
	bool had_setting = false;
	Variant previous;
};

class SourceDirsScope {
public:
	explicit SourceDirsScope(const PackedStringArray &p_dirs);
	~SourceDirsScope();

private:
	bool had_setting = false;
	Variant previous;
};

class HaxelibDirScope {
public:
	explicit HaxelibDirScope(const String &p_dir);
	~HaxelibDirScope();

private:
	bool had_setting = false;
	Variant previous;
};

class GDScriptGlobalClassScope {
public:
	GDScriptGlobalClassScope(const String &p_name, const String &p_base, const String &p_path);
	~GDScriptGlobalClassScope();

private:
	String name;
};

HashSet<String> completion_names(const String &p_code, const String &p_path = String());

} //namespace TestHaxe
