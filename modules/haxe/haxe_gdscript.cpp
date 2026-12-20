/**************************************************************************/
/*  haxe_gdscript.cpp                                                     */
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

#include "haxe_gdscript.h"

#include "haxe_api_index.h"

#include "modules/modules_enabled.gen.h" // For gdscript.

#ifdef MODULE_GDSCRIPT_ENABLED
#include "modules/gdscript/gdscript.h"
#endif

#include "core/config/engine.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/object/script_language.h"
#include "core/templates/local_vector.h"

HaxeGDScriptLibrary *HaxeGDScriptLibrary::singleton = nullptr;

namespace {

bool gd_is_ident_start(char32_t p_char) {
	return (p_char >= 'a' && p_char <= 'z') || (p_char >= 'A' && p_char <= 'Z') || p_char == '_';
}

bool gd_is_ident_char(char32_t p_char) {
	return gd_is_ident_start(p_char) || (p_char >= '0' && p_char <= '9');
}

bool haxe_is_keyword(const String &p_name) {
	static const char *keywords[] = {
		"abstract", "as", "break", "case", "cast", "catch", "class", "continue",
		"default", "do", "dynamic", "else", "enum", "extends", "extern", "false",
		"final", "for", "function", "if", "implements", "import", "in", "inline",
		"interface", "is", "macro", "new", "null", "operator", "overload",
		"override", "package", "private", "public", "return", "static", "switch",
		"this", "throw", "trace", "true", "try", "typedef", "untyped", "using",
		"var", "while",
		"Bool", "Class", "Dynamic", "Enum", "EnumValue", "Float", "Int",
		"Iterable", "Iterator", "Null", "String", "Void",
		nullptr
	};
	for (int i = 0; keywords[i] != nullptr; i++) {
		if (p_name == keywords[i]) {
			return true;
		}
	}
	return false;
}

String haxe_safe_ident(const String &p_name) {
	String result;
	for (int i = 0; i < p_name.length(); i++) {
		result += gd_is_ident_char(p_name[i]) ? String::chr(p_name[i]) : String("_");
	}
	if (result.is_empty()) {
		result = "_";
	}
	if (!gd_is_ident_start(result[0])) {
		result = "_" + result;
	}
	if (haxe_is_keyword(result)) {
		result += "_";
	}
	return result;
}

String strip_gdscript_comment(const String &p_line) {
	bool in_string = false;
	char32_t quote = 0;
	for (int i = 0; i < p_line.length(); i++) {
		char32_t c = p_line[i];
		if (in_string) {
			if (c == '\\') {
				i++;
				continue;
			}
			if (c == quote) {
				in_string = false;
			}
			continue;
		}
		if (c == '"' || c == '\'') {
			in_string = true;
			quote = c;
			continue;
		}
		if (c == '#') {
			return p_line.substr(0, i);
		}
	}
	return p_line;
}

int leading_indent(const String &p_line) {
	int i = 0;
	while (i < p_line.length() && (p_line[i] == ' ' || p_line[i] == '\t')) {
		i++;
	}
	return i;
}

bool gdscript_line_has_word(const String &p_line, const String &p_word) {
	int start = 0;
	while (true) {
		const int at = p_line.find(p_word, start);
		if (at < 0) {
			return false;
		}
		const bool left_ok = at == 0 || !gd_is_ident_char(p_line[at - 1]);
		const int end = at + p_word.length();
		const bool right_ok = end >= p_line.length() || !gd_is_ident_char(p_line[end]);
		if (left_ok && right_ok) {
			return true;
		}
		start = at + 1;
	}
}

bool gdscript_function_is_coroutine(const Vector<String> &p_lines, int p_header_index, int p_end = -1) {
	const int header_indent = leading_indent(p_lines[p_header_index]);
	const int end = p_end < 0 ? p_lines.size() : p_end;
	for (int i = p_header_index + 1; i < end; i++) {
		const String raw = p_lines[i];
		if (raw.strip_edges().is_empty()) {
			continue;
		}
		if (leading_indent(raw) <= header_indent) {
			break;
		}
		const String line = strip_gdscript_comment(raw);
		if (gdscript_line_has_word(line, "await") || gdscript_line_has_word(line, "yield")) {
			return true;
		}
	}
	return false;
}

Vector<String> split_top_level(const String &p_text, char32_t p_separator) {
	Vector<String> parts;
	int depth = 0;
	bool in_string = false;
	char32_t quote = 0;
	int start = 0;
	for (int i = 0; i < p_text.length(); i++) {
		char32_t c = p_text[i];
		if (in_string) {
			if (c == '\\') {
				i++;
				continue;
			}
			if (c == quote) {
				in_string = false;
			}
			continue;
		}
		if (c == '"' || c == '\'') {
			in_string = true;
			quote = c;
			continue;
		}
		if (c == '(' || c == '[' || c == '{') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}') {
			depth--;
		} else if (c == p_separator && depth == 0) {
			parts.push_back(p_text.substr(start, i - start));
			start = i + 1;
		}
	}
	parts.push_back(p_text.substr(start));
	return parts;
}

int find_default_separator(const String &p_text) {
	int depth = 0;
	bool in_string = false;
	char32_t quote = 0;
	for (int i = 0; i < p_text.length(); i++) {
		char32_t c = p_text[i];
		if (in_string) {
			if (c == '\\') {
				i++;
				continue;
			}
			if (c == quote) {
				in_string = false;
			}
			continue;
		}
		if (c == '"' || c == '\'') {
			in_string = true;
			quote = c;
			continue;
		}
		if (c == '(' || c == '[' || c == '{') {
			depth++;
			continue;
		}
		if (c == ')' || c == ']' || c == '}') {
			depth--;
			continue;
		}
		if (c != '=' || depth != 0) {
			continue;
		}
		char32_t previous = i > 0 ? p_text[i - 1] : 0;
		char32_t next = i + 1 < p_text.length() ? p_text[i + 1] : 0;
		if (previous == '=' || previous == '!' || previous == '<' || previous == '>' || next == '=') {
			continue;
		}
		return i;
	}
	return -1;
}

String gdscript_type_to_haxe(const String &p_type) {
	String type = p_type.strip_edges();
	if (type.is_empty()) {
		return "Dynamic";
	}
	int property_colon = type.find(":");
	if (property_colon >= 0) {
		type = type.substr(0, property_colon).strip_edges();
		if (type.is_empty()) {
			return "Dynamic";
		}
	}
	if (type.contains("|")) {
		return "Dynamic";
	}
	int bracket = type.find("[");
	if (bracket > 0) {
		String head = type.substr(0, bracket).strip_edges();
		int close = type.rfind("]");
		String inner = close > bracket ? type.substr(bracket + 1, close - bracket - 1) : String();
		if (head == "Array") {
			String element = inner.strip_edges();
			return element.is_empty() ? String("Array<Dynamic>") : "Array<" + gdscript_type_to_haxe(element) + ">";
		}
		if (head == "Dictionary") {
			return "godot.Dictionary";
		}
		return gdscript_type_to_haxe(head);
	}
	if (type == "void") {
		return "Void";
	}
	if (type == "bool") {
		return "Bool";
	}
	if (type == "int") {
		return "Int";
	}
	if (type == "float") {
		return "Float";
	}
	if (type == "String") {
		return "String";
	}
	if (type == "StringName" || type == "NodePath") {
		return "String";
	}
	if (type == "Variant" || type == "Nil") {
		return "Dynamic";
	}
	if (type == "Array") {
		return "Array<Dynamic>";
	}
	if (type == "Dictionary") {
		return "godot.Dictionary";
	}
	if (type == "Callable") {
		return "godot.Callable";
	}
	if (type == "Signal") {
		return "godot.Signal";
	}
	int dot = type.find(".");
	if (dot > 0) {
		String owner = type.substr(0, dot).strip_edges();
		if (HaxeApiIndex::get_singleton()->ensure_loaded() && HaxeApiIndex::get_singleton()->has_class(owner)) {
			return "Int";
		}
		String rest = type.substr(dot + 1).strip_edges();
		if (rest.contains(".")) {
			return owner + "." + rest.replace(".", "_");
		}
		return type;
	}
	if (HaxeApiIndex::get_singleton()->ensure_loaded()) {
		if (HaxeApiIndex::get_singleton()->has_class(type)) {
			return "godot." + type;
		}
		if (HaxeApiIndex::get_singleton()->has_global_enum(type)) {
			return "godot.GD." + type;
		}
	}
	if (!gd_is_ident_start(type[0])) {
		return "Dynamic";
	}
	return type;
}

String infer_gdscript_literal_type(const String &p_value) {
	String value = p_value.strip_edges();
	if (value.is_empty()) {
		return "Dynamic";
	}
	if (value == "true" || value == "false") {
		return "Bool";
	}
	if (value == "null") {
		return "Dynamic";
	}
	if (value.begins_with("\"") || value.begins_with("\'")) {
		return "String";
	}
	if (value.begins_with("[") || value.begins_with("{")) {
		return "Dynamic";
	}
	if (value == "Vector2" || value.begins_with("Vector2(")) {
		return "godot.Vector2";
	}
	if (value.begins_with("Vector2i(")) {
		return "godot.Vector2i";
	}
	if (value.begins_with("Vector3(")) {
		return "godot.Vector3";
	}
	if (value.begins_with("Vector3i(")) {
		return "godot.Vector3i";
	}
	if (value.begins_with("Color(")) {
		return "godot.Color";
	}
	bool digits = false;
	bool dot = false;
	for (int i = 0; i < value.length(); i++) {
		char32_t c = value[i];
		if (c == '_' || (c >= '0' && c <= '9')) {
			digits = true;
			continue;
		}
		if (c == '.') {
			dot = true;
			continue;
		}
		return "Dynamic";
	}
	if (digits) {
		return dot ? "Float" : "Int";
	}
	return "Dynamic";
}

HaxeArgumentInfo parse_gdscript_argument(const String &p_text) {
	HaxeArgumentInfo argument;
	String text = p_text.strip_edges();
	if (text.is_empty()) {
		return argument;
	}
	int separator = find_default_separator(text);
	String declaration = text;
	if (separator >= 0) {
		declaration = text.substr(0, separator).strip_edges();
		argument.optional = true;
		bool inferred = declaration.ends_with(":");
		if (inferred) {
			declaration = declaration.substr(0, declaration.length() - 1).strip_edges();
			argument.type = infer_gdscript_literal_type(text.substr(separator + 1));
		}
	}
	int colon = declaration.find(":");
	if (colon >= 0) {
		argument.name = declaration.substr(0, colon).strip_edges();
		if (argument.type.is_empty()) {
			argument.type = gdscript_type_to_haxe(declaration.substr(colon + 1));
		}
	} else {
		argument.name = declaration;
		if (argument.type.is_empty()) {
			argument.type = "Dynamic";
		}
	}
	return argument;
}

void split_gdscript_declaration(const String &p_text, String &r_name, String &r_type) {
	String text = p_text.strip_edges();
	String default_value;
	int separator = find_default_separator(text);
	if (separator >= 0) {
		default_value = text.substr(separator + 1).strip_edges();
		String head = text.substr(0, separator).strip_edges();
		if (head.ends_with(":")) {
			head = head.substr(0, head.length() - 1).strip_edges();
			r_type = infer_gdscript_literal_type(default_value);
		}
		text = head;
	}
	int colon = text.find(":");
	if (colon >= 0) {
		r_name = text.substr(0, colon).strip_edges();
		if (r_type.is_empty()) {
			r_type = gdscript_type_to_haxe(text.substr(colon + 1));
		}
	} else {
		r_name = text;
		if (r_type.is_empty() && !default_value.is_empty()) {
			r_type = infer_gdscript_literal_type(default_value);
		}
		if (r_type.is_empty()) {
			r_type = "Dynamic";
		}
	}
}

bool extract_parenthesized(const String &p_text, String &r_inner, int &r_close) {
	int open = p_text.find("(");
	if (open < 0) {
		return false;
	}
	int depth = 0;
	bool in_string = false;
	char32_t quote = 0;
	for (int i = open; i < p_text.length(); i++) {
		char32_t c = p_text[i];
		if (in_string) {
			if (c == '\\') {
				i++;
				continue;
			}
			if (c == quote) {
				in_string = false;
			}
			continue;
		}
		if (c == '"' || c == '\'') {
			in_string = true;
			quote = c;
			continue;
		}
		if (c == '(') {
			depth++;
		} else if (c == ')') {
			depth--;
			if (depth == 0) {
				r_inner = p_text.substr(open + 1, i - open - 1);
				r_close = i;
				return true;
			}
		}
	}
	return false;
}

} //namespace

static void parse_gdscript_body(const Vector<String> &p_lines, int p_begin, int p_end, int p_indent, HaxeClassInfo &r_target, Vector<HaxeInnerClassInfo> &r_inner, const String &p_inner_path, const String &p_outer_name) {
	bool pending_export = false;

	for (int index = p_begin; index < p_end; index++) {
		String raw = p_lines[index];
		if (raw.ends_with("\r")) {
			raw = raw.substr(0, raw.length() - 1);
		}
		String stripped = raw.strip_edges();
		if (stripped.is_empty() || stripped.begins_with("#")) {
			continue;
		}
		if (leading_indent(raw) != p_indent) {
			continue;
		}
		String content = strip_gdscript_comment(stripped).strip_edges();
		if (content.is_empty()) {
			continue;
		}

		while (content.begins_with("@")) {
			int cursor = 1;
			while (cursor < content.length() && gd_is_ident_char(content[cursor])) {
				cursor++;
			}
			String annotation = content.substr(1, cursor - 1);
			if (cursor < content.length() && content[cursor] == '(') {
				int depth = 0;
				bool in_string = false;
				char32_t quote = 0;
				for (; cursor < content.length(); cursor++) {
					char32_t c = content[cursor];
					if (in_string) {
						if (c == '\\') {
							cursor++;
							continue;
						}
						if (c == quote) {
							in_string = false;
						}
						continue;
					}
					if (c == '"' || c == '\'') {
						in_string = true;
						quote = c;
						continue;
					}
					if (c == '(') {
						depth++;
					} else if (c == ')') {
						depth--;
						if (depth == 0) {
							cursor++;
							break;
						}
					}
				}
			}
			if (annotation.begins_with("export")) {
				pending_export = true;
			}
			if (annotation == "tool") {
				r_target.is_tool = true;
			}
			content = content.substr(cursor).strip_edges();
		}
		if (content.is_empty()) {
			continue;
		}
		bool exported = pending_export;
		pending_export = false;

		if (p_inner_path.is_empty() && content.begins_with("class_name")) {
			r_target.name = content.substr(String("class_name").length()).strip_edges();
			continue;
		}
		if (p_inner_path.is_empty() && content.begins_with("extends")) {
			String base = content.substr(String("extends").length()).strip_edges();
			if (base.begins_with("\"") || base.begins_with("\'")) {
				base = base.substr(1, base.length() - 2);
			}
			r_target.base = base;
			continue;
		}
		if (content.begins_with("class ")) {
			String rest = content.substr(String("class ").length()).strip_edges();
			int name_end = 0;
			while (name_end < rest.length() && gd_is_ident_char(rest[name_end])) {
				name_end++;
			}
			String class_name = rest.substr(0, name_end);
			String tail = rest.substr(name_end).strip_edges();
			String declared_base;
			if (tail.begins_with("extends")) {
				declared_base = tail.substr(String("extends").length()).strip_edges();
				if (declared_base.ends_with(":")) {
					declared_base = declared_base.substr(0, declared_base.length() - 1).strip_edges();
				}
				if (declared_base.begins_with("\"") || declared_base.begins_with("\'")) {
					declared_base = declared_base.substr(1, declared_base.length() - 2);
				}
			}
			if (class_name.is_empty()) {
				continue;
			}
			int body_end = index + 1;
			while (body_end < p_end) {
				String line = p_lines[body_end].strip_edges();
				if (!line.is_empty() && !line.begins_with("#") && leading_indent(p_lines[body_end]) <= p_indent) {
					break;
				}
				body_end++;
			}
			int body_indent = -1;
			for (int look = index + 1; look < body_end; look++) {
				String line = p_lines[look].strip_edges();
				if (line.is_empty() || line.begins_with("#")) {
					continue;
				}
				body_indent = leading_indent(p_lines[look]);
				break;
			}
			const String inner_path = p_inner_path.is_empty() ? class_name : p_inner_path + "." + class_name;
			String haxe_name = inner_path.replace(".", "_");
			if (!p_outer_name.is_empty() && haxe_name == p_outer_name) {
				haxe_name += "_";
			}
			bool taken = true;
			while (taken) {
				taken = false;
				for (const HaxeInnerClassInfo &other : r_inner) {
					if (other.name == haxe_name) {
						taken = true;
						break;
					}
				}
				if (taken) {
					haxe_name += "_";
				}
			}
			HaxeInnerClassInfo inner;
			inner.name = haxe_name;
			inner.path = inner_path;
			inner.declared_base = declared_base;
			inner.line = index;
			if (body_indent > p_indent) {
				HaxeClassInfo body;
				parse_gdscript_body(p_lines, index + 1, body_end, body_indent, body, r_inner, inner_path, p_outer_name);
				inner.enums = body.enums;
				inner.variables = body.variables;
				inner.functions = body.functions;
			}
			r_inner.push_back(inner);
			index = body_end - 1;
			continue;
		}
		if (content.begins_with("static func ")) {
			HaxeFunctionInfo function;
			function.name = content.substr(String("static func ").length()).strip_edges();
			function.is_static = true;
			function.line = index;
			int paren = function.name.find("(");
			bool ok = false;
			if (paren >= 0) {
				String signature = function.name;
				function.name = signature.substr(0, paren).strip_edges();
				String inner;
				int close = -1;
				if (extract_parenthesized(signature, inner, close)) {
					for (const String &part : split_top_level(inner, ',')) {
						HaxeArgumentInfo argument = parse_gdscript_argument(part);
						if (argument.name.is_empty()) {
							continue;
						}
						function.arguments.push_back(argument);
					}
					String tail = signature.substr(close + 1).strip_edges();
					if (tail.ends_with(":")) {
						tail = tail.substr(0, tail.length() - 1).strip_edges();
					}
					if (tail.begins_with("->")) {
						function.return_type = gdscript_type_to_haxe(tail.substr(2));
					} else {
						function.return_type = "Dynamic";
					}
					ok = !function.name.is_empty();
				}
			}
			if (ok) {
				function.is_coroutine = gdscript_function_is_coroutine(p_lines, index, p_end);
				r_target.functions.push_back(function);
			}
			continue;
		}
		if (content.begins_with("func ")) {
			HaxeFunctionInfo function;
			String signature = content.substr(String("func ").length()).strip_edges();
			int paren = signature.find("(");
			if (paren >= 0) {
				function.name = signature.substr(0, paren).strip_edges();
				String inner;
				int close = -1;
				if (extract_parenthesized(signature, inner, close)) {
					for (const String &part : split_top_level(inner, ',')) {
						HaxeArgumentInfo argument = parse_gdscript_argument(part);
						if (argument.name.is_empty()) {
							continue;
						}
						function.arguments.push_back(argument);
					}
					String tail = signature.substr(close + 1).strip_edges();
					if (tail.ends_with(":")) {
						tail = tail.substr(0, tail.length() - 1).strip_edges();
					}
					if (tail.begins_with("->")) {
						function.return_type = gdscript_type_to_haxe(tail.substr(2));
					} else {
						function.return_type = "Dynamic";
					}
				}
				if (!function.name.is_empty()) {
					function.line = index;
					function.is_coroutine = gdscript_function_is_coroutine(p_lines, index, p_end);
					r_target.functions.push_back(function);
				}
			}
			continue;
		}
		if (content.begins_with("enum ")) {
			String rest = content.substr(String("enum ").length()).strip_edges();
			int brace = rest.find("{");
			HaxeEnumInfo enum_info;
			enum_info.line = index;
			enum_info.name = (brace >= 0 ? rest.substr(0, brace) : rest).strip_edges();
			String body = brace >= 0 ? rest.substr(brace + 1) : String();
			int guard = 0;
			while (body.find("}") < 0 && index + 1 < p_end && guard++ < 4096) {
				index++;
				body += "\n" + strip_gdscript_comment(p_lines[index]);
			}
			int close = body.find("}");
			if (close >= 0) {
				body = body.substr(0, close);
			}
			String normalized = body.replace("\r", " ").replace("\n", ",");
			for (const String &entry : split_top_level(normalized, ',')) {
				String value = entry.strip_edges();
				if (!value.is_empty()) {
					enum_info.entries.push_back(value);
				}
			}
			if (!enum_info.name.is_empty() && !enum_info.entries.is_empty()) {
				r_target.enums.push_back(enum_info);
			}
			continue;
		}
		if (content.begins_with("signal ")) {
			String signature = content.substr(String("signal ").length()).strip_edges();
			String name = signature;
			int paren = name.find("(");
			if (paren >= 0) {
				name = name.substr(0, paren);
			}
			HaxeMemberInfo member;
			member.name = name.strip_edges();
			member.type = "godot.Signal";
			member.line = index;
			if (!member.name.is_empty()) {
				r_target.variables.push_back(member);
			}
			continue;
		}
		if (content.begins_with("static var ")) {
			HaxeMemberInfo member;
			member.is_static = true;
			member.line = index;
			split_gdscript_declaration(content.substr(String("static var ").length()), member.name, member.type);
			if (!member.name.is_empty()) {
				r_target.variables.push_back(member);
			}
			continue;
		}
		if (content.begins_with("var ")) {
			HaxeMemberInfo member;
			member.exported = exported;
			member.line = index;
			split_gdscript_declaration(content.substr(String("var ").length()), member.name, member.type);
			if (!member.name.is_empty()) {
				r_target.variables.push_back(member);
				if (member.exported) {
					r_target.members.push_back(member);
				}
			}
			continue;
		}
		if (content.begins_with("const ")) {
			HaxeMemberInfo member;
			member.is_static = true;
			member.constant = true;
			member.line = index;
			split_gdscript_declaration(content.substr(String("const ").length()), member.name, member.type);
			if (!member.name.is_empty()) {
				r_target.variables.push_back(member);
			}
			continue;
		}
	}
}

Error parse_gdscript_source(const String &p_source, const String &p_path, HaxeClassInfo &r_info) {
	r_info = HaxeClassInfo();
	r_info.path = p_path;
	r_info.valid = true;

	Vector<String> lines = p_source.split("\n");
	String outer_name;
	for (const String &line : lines) {
		if (leading_indent(line) != 0) {
			continue;
		}
		String content = strip_gdscript_comment(line.strip_edges()).strip_edges();
		if (content.begins_with("class_name")) {
			outer_name = content.substr(String("class_name").length()).strip_edges();
			break;
		}
	}
	parse_gdscript_body(lines, 0, lines.size(), 0, r_info, r_info.inner_classes, String(), outer_name);
	return OK;
}

HaxeGDScriptLibrary *HaxeGDScriptLibrary::get_singleton() {
	if (singleton == nullptr) {
		singleton = memnew(HaxeGDScriptLibrary);
	}
	return singleton;
}

void HaxeGDScriptLibrary::index() {
	entries.clear();
	names.clear();

	LocalVector<StringName> globals;
	ScriptServer::get_global_class_list(globals);
	String new_signature;
	for (const StringName &global : globals) {
		String class_name = global;
		if (class_name.is_empty()) {
			continue;
		}
		if (String(ScriptServer::get_global_class_language(global)) != "GDScript") {
			continue;
		}
		String path = ScriptServer::get_global_class_path(class_name);
		if (path.is_empty()) {
			continue;
		}
		HaxeGDScriptEntry entry;
		entry.name = class_name;
		entry.path = path;
		entry.declared_base = ScriptServer::get_global_class_base(class_name);
		entry.native_base = ScriptServer::get_global_class_native_base(class_name);
		if (entry.native_base.is_empty()) {
			entry.native_base = "RefCounted";
		}
		entries[class_name] = entry;
		names.push_back(class_name);
		new_signature += class_name + ":" + path + ":" + itos((int64_t)FileAccess::get_modified_time(path)) + "\n";
	}
	names.sort();

	for (KeyValue<String, HaxeGDScriptEntry> &item : entries) {
		HaxeGDScriptEntry &entry = item.value;
		if (!entry.declared_base.is_empty() && entries.has(entry.declared_base)) {
			entry.stub_base = entry.declared_base;
			continue;
		}
		String resolved;
		if (entry.declared_base.contains("/")) {
			for (const KeyValue<String, HaxeGDScriptEntry> &other : entries) {
				if (other.value.path == entry.declared_base) {
					resolved = other.key;
					break;
				}
			}
		}
		if (!resolved.is_empty()) {
			entry.stub_base = resolved;
		} else {
			entry.stub_base = "godot." + entry.native_base;
		}
	}

	signature = new_signature;
}

bool HaxeGDScriptLibrary::ensure_indexed() {
	MutexLock lock(mutex);
	const bool editor = Engine::get_singleton() != nullptr && Engine::get_singleton()->is_editor_hint();
	if (!editor && !entries.is_empty()) {
		return true;
	}
	String current;
	LocalVector<StringName> globals;
	ScriptServer::get_global_class_list(globals);
	for (const StringName &global : globals) {
		String class_name = global;
		if (class_name.is_empty() || String(ScriptServer::get_global_class_language(global)) != "GDScript") {
			continue;
		}
		String path = ScriptServer::get_global_class_path(class_name);
		current += class_name + ":" + path + ":" + itos((int64_t)FileAccess::get_modified_time(path)) + "\n";
	}
	if (current != signature) {
		index();
	}
	return !entries.is_empty();
}

bool HaxeGDScriptLibrary::has_type(const String &p_name) {
	if (p_name.is_empty()) {
		return false;
	}
	if (!ensure_indexed()) {
		return false;
	}
	MutexLock lock(mutex);
	return entries.has(p_name);
}

bool HaxeGDScriptLibrary::get_entry(const String &p_name, HaxeGDScriptEntry &r_entry) {
	if (p_name.is_empty() || !ensure_indexed()) {
		return false;
	}
	MutexLock lock(mutex);
	if (!entries.has(p_name)) {
		return false;
	}
	r_entry = entries[p_name];
	return true;
}

bool HaxeGDScriptLibrary::get_type_info(const String &p_name, HaxeClassInfo &r_info) {
	HaxeGDScriptEntry entry;
	if (!get_entry(p_name, entry)) {
		return false;
	}
	Error error = OK;
	String source = FileAccess::get_file_as_string(entry.path, &error);
	if (error != OK || source.is_empty()) {
		return false;
	}
	HaxeClassInfo info;
	if (parse_gdscript_source(source, entry.path, info) != OK) {
		return false;
	}
	if (info.name.is_empty()) {
		info.name = entry.name;
	}
	info.fq_name = entry.name;
	r_info = info;
	return true;
}

const Vector<String> &HaxeGDScriptLibrary::get_type_names() {
	ensure_indexed();
	return names;
}

namespace {

bool find_inner_class_script(const Ref<Script> &p_outer, const String &p_path, const Ref<Script> &p_target, String &r_name) {
	HashMap<StringName, Variant> constants;
	p_outer->get_constants(&constants);
	for (const KeyValue<StringName, Variant> &item : constants) {
		Object *value = item.value;
		Script *sub = Object::cast_to<Script>(value);
		if (sub == nullptr) {
			continue;
		}
		const String path = p_path.is_empty() ? String(item.key) : p_path + "." + String(item.key);
		if (sub == p_target.ptr()) {
			r_name = path.replace(".", "_");
			return true;
		}
		Ref<Script> sub_ref = Ref<Script>(sub);
		if (find_inner_class_script(sub_ref, path, p_target, r_name)) {
			return true;
		}
	}
	return false;
}

} //namespace

String HaxeGDScriptLibrary::get_inner_class_name(const Ref<Script> &p_script) {
	if (p_script.is_null()) {
		return String();
	}
#ifdef MODULE_GDSCRIPT_ENABLED
	const GDScript *gdscript = Object::cast_to<GDScript>(p_script.ptr());
	if (gdscript == nullptr || gdscript->is_root_script() || gdscript->get_local_name() == StringName()) {
		return String();
	}
#else
	return String();
#endif
	const uint64_t id = p_script->get_instance_id();
	{
		MutexLock lock(mutex);
		if (inner_class_names.has(id)) {
			return inner_class_names[id];
		}
	}
	if (!ensure_indexed()) {
		return String();
	}
	Vector<HaxeGDScriptEntry> globals;
	{
		MutexLock lock(mutex);
		globals.reserve(names.size());
		for (const String &name : names) {
			globals.push_back(entries[name]);
		}
	}
	String result;
	for (const HaxeGDScriptEntry &entry : globals) {
		Ref<Script> script = ResourceLoader::load(entry.path);
		if (script.is_null()) {
			continue;
		}
		if (find_inner_class_script(script, String(), p_script, result)) {
			break;
		}
	}
	{
		MutexLock lock(mutex);
		inner_class_names[id] = result;
	}
	return result;
}

Error HaxeGDScriptLibrary::generate_stubs(const String &p_dir, String &r_error) {
	ensure_indexed();

	Error error = DirAccess::make_dir_recursive_absolute(p_dir);
	if (error != OK && error != ERR_ALREADY_EXISTS) {
		r_error = vformat("Cannot create the generated directory '%s'.", p_dir);
		return error;
	}

	MutexLock lock(mutex);
	HashMap<String, HaxeClassInfo> infos;
	for (const KeyValue<String, HaxeGDScriptEntry> &item : entries) {
		Error read_error = OK;
		String source = FileAccess::get_file_as_string(item.value.path, &read_error);
		if (read_error != OK || source.is_empty()) {
			continue;
		}
		HaxeClassInfo info;
		if (parse_gdscript_source(source, item.value.path, info) != OK) {
			continue;
		}
		if (info.name.is_empty()) {
			info.name = item.key;
		}
		infos[item.key] = info;
	}

	HashSet<String> written;
	for (const KeyValue<String, HaxeGDScriptEntry> &item : entries) {
		const HaxeGDScriptEntry &entry = item.value;
		if (!infos.has(item.key)) {
			continue;
		}
		HashSet<String> reserved;
		if (HaxeApiIndex::get_singleton()->ensure_loaded()) {
			for (const String &member : HaxeApiIndex::get_singleton()->get_member_names(entry.native_base)) {
				reserved.insert(member);
			}
		}
		String ancestor = entry.declared_base;
		int guard = 0;
		while (!ancestor.is_empty() && infos.has(ancestor) && guard++ < 64) {
			for (const HaxeMemberInfo &member : infos[ancestor].variables) {
				reserved.insert(member.name);
			}
			for (const HaxeFunctionInfo &function : infos[ancestor].functions) {
				reserved.insert(function.name);
			}
			ancestor = infos[ancestor].base;
		}

		String stub = generate_gdscript_stub(entry, infos[item.key], reserved);
		written.insert(item.key);
		const String path = p_dir.path_join(item.key + ".hx");
		Ref<FileAccess> existing = FileAccess::open(path, FileAccess::READ);
		if (existing.is_valid() && existing->get_as_utf8_string() == stub) {
			continue;
		}
		Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
		if (file.is_null()) {
			r_error = vformat("Cannot write the GDScript stub '%s'.", path);
			return ERR_CANT_CREATE;
		}
		file->store_string(stub);
	}

	String marker = "// Generated by the Haxe Godot module from the GDScript class";
	for (const String &file : DirAccess::get_files_at(p_dir)) {
		if (!file.ends_with(".hx")) {
			continue;
		}
		String base = file.substr(0, file.length() - 3);
		if (written.has(base)) {
			continue;
		}
		const String path = p_dir.path_join(file);
		Ref<FileAccess> existing = FileAccess::open(path, FileAccess::READ);
		if (existing.is_null()) {
			continue;
		}
		if (!existing->get_as_utf8_string().begins_with(marker)) {
			continue;
		}
		existing->close();
		DirAccess::remove_absolute(path);
	}

	return OK;
}

void HaxeGDScriptLibrary::build_inner_types() {
	Vector<HaxeGDScriptEntry> globals;
	{
		MutexLock lock(mutex);
		globals.reserve(names.size());
		for (const String &name : names) {
			globals.push_back(entries[name]);
		}
	}
	HashMap<String, HaxeClassInfo> types;
	for (const HaxeGDScriptEntry &entry : globals) {
		Error error = OK;
		const String source = FileAccess::get_file_as_string(entry.path, &error);
		if (error != OK || source.is_empty()) {
			continue;
		}
		HaxeClassInfo file_info;
		if (parse_gdscript_source(source, entry.path, file_info) != OK) {
			continue;
		}
		for (const HaxeInnerClassInfo &inner : file_info.inner_classes) {
			HaxeClassInfo type;
			type.valid = true;
			type.name = inner.name;
			type.fq_name = entry.name + "." + inner.name;
			type.path = entry.path;
			type.base = inner.declared_base;
			type.enums = inner.enums;
			type.variables = inner.variables;
			type.functions = inner.functions;
			types[inner.name] = type;
			types[type.fq_name] = type;
		}
	}
	MutexLock lock(mutex);
	inner_types = types;
	inner_types_built = true;
}

bool HaxeGDScriptLibrary::get_inner_type_info(const String &p_name, HaxeClassInfo &r_info) {
	if (p_name.is_empty() || !ensure_indexed()) {
		return false;
	}
	{
		MutexLock lock(mutex);
		if (inner_types_built) {
			if (!inner_types.has(p_name)) {
				return false;
			}
			r_info = inner_types[p_name];
			return true;
		}
	}
	build_inner_types();
	MutexLock lock(mutex);
	if (!inner_types.has(p_name)) {
		return false;
	}
	r_info = inner_types[p_name];
	return true;
}

void HaxeGDScriptLibrary::invalidate() {
	MutexLock lock(mutex);
	signature = String();
	entries.clear();
	names.clear();
	inner_class_names.clear();
	inner_types.clear();
	inner_types_built = false;
}

namespace {

String gdscript_enum_block(const HaxeEnumInfo &p_enum, const String &p_name) {
	String source;
	source += "enum abstract " + p_name + "(Int) {\n";
	for (const String &entry : p_enum.entries) {
		int equals = entry.find("=");
		if (equals >= 0) {
			source += "\tvar " + haxe_safe_ident(entry.substr(0, equals).strip_edges()) + " = " + entry.substr(equals + 1).strip_edges() + ";\n";
		} else {
			source += "\tvar " + haxe_safe_ident(entry) + ";\n";
		}
	}
	source += "\t@:from public static inline function __hxgodotFromInt(value:Int):" + p_name + " return cast value;\n";
	source += "\t@:to public inline function __hxgodotToInt():Int return this;\n";
	source += "}\n\n";
	return source;
}

void reserve_gdscript_members(const Vector<HaxeMemberInfo> &p_variables, const Vector<HaxeFunctionInfo> &p_functions, HashSet<String> &r_reserved) {
	for (const HaxeMemberInfo &member : p_variables) {
		r_reserved.insert(member.name);
	}
	for (const HaxeFunctionInfo &function : p_functions) {
		r_reserved.insert(function.name);
	}
}

String global_class_path(const String &p_name) {
	LocalVector<StringName> globals;
	ScriptServer::get_global_class_list(globals);
	for (const StringName &global : globals) {
		if (String(global) != p_name) {
			continue;
		}
		if (String(ScriptServer::get_global_class_language(global)) != "GDScript") {
			return String();
		}
		return ScriptServer::get_global_class_path(p_name);
	}
	return String();
}

bool is_inner_class_path(const HaxeInnerClassInfo &p_inner, const String &p_name) {
	if (p_inner.path == p_name || p_inner.name == p_name) {
		return true;
	}
	return !p_name.contains(".") && p_inner.path.get_slice(".", p_inner.path.get_slice_count(".") - 1) == p_name;
}

String resolve_inner_class_base(const String &p_base, const HaxeGDScriptEntry &p_entry, const HaxeClassInfo &p_info) {
	if (p_base.is_empty()) {
		return "godot.RefCounted";
	}
	for (const HaxeInnerClassInfo &inner : p_info.inner_classes) {
		if (is_inner_class_path(inner, p_base)) {
			return inner.name;
		}
	}
	if (p_base == p_entry.name) {
		return p_entry.name;
	}
	const String path = global_class_path(p_base);
	if (!path.is_empty()) {
		return p_base;
	}
	if (p_base.contains("/")) {
		LocalVector<StringName> globals;
		ScriptServer::get_global_class_list(globals);
		for (const StringName &global : globals) {
			if (String(ScriptServer::get_global_class_language(global)) != "GDScript") {
				continue;
			}
			if (ScriptServer::get_global_class_path(global) == p_base) {
				return String(global);
			}
		}
	}
	if (HaxeApiIndex::get_singleton()->ensure_loaded() && HaxeApiIndex::get_singleton()->has_class(p_base)) {
		return "godot." + p_base;
	}
	return p_base;
}

void reserve_inner_class_base_members(const String &p_base, const HaxeGDScriptEntry &p_entry, const HaxeClassInfo &p_info, HashSet<String> &r_reserved) {
	if (p_base.is_empty()) {
		return;
	}
	for (const HaxeInnerClassInfo &inner : p_info.inner_classes) {
		if (is_inner_class_path(inner, p_base)) {
			reserve_gdscript_members(inner.variables, inner.functions, r_reserved);
			return;
		}
	}
	if (p_base == p_entry.name) {
		reserve_gdscript_members(p_info.variables, p_info.functions, r_reserved);
		return;
	}
	const String path = global_class_path(p_base);
	if (path.is_empty()) {
		return;
	}
	Error error = OK;
	const String source = FileAccess::get_file_as_string(path, &error);
	if (error != OK || source.is_empty()) {
		return;
	}
	HaxeClassInfo base_info;
	if (parse_gdscript_source(source, path, base_info) == OK) {
		reserve_gdscript_members(base_info.variables, base_info.functions, r_reserved);
	}
}

String generate_gdscript_class(const HaxeGDScriptEntry &p_entry, const String &p_class_name, const String &p_base, const String &p_inner_path, const Vector<HaxeFunctionInfo> &p_functions, const Vector<HaxeMemberInfo> &p_variables, HashSet<String> &r_reserved) {
	String source;
	source += "@:keep\n";
	source += "class " + p_class_name + " extends " + p_base + " {\n";
	source += "\t/** Path of the GDScript source this class wraps. */\n";
	source += "\tpublic static inline var __hxgodotGdPath:String = " + String("\"") + p_entry.path + "\";\n";
	if (!p_inner_path.is_empty()) {
		source += "\n\t/** Path of this class inside the GDScript file. */\n";
		source += "\tpublic static inline var __hxgodotGdClass:String = \"" + p_inner_path + "\";\n";
	}
	source += "\n";
	source += "\t/** The loaded GDScript resource, the receiver of static calls. */\n";
	source += "\t@:noCompletion public static function __hxgodotScript():Dynamic {\n";
	if (p_inner_path.is_empty()) {
		source += "\t\treturn godot.GD.load(__hxgodotGdPath);\n";
	} else {
		source += "\t\treturn hxgodot.NativeObject.getInnerScript(__hxgodotGdPath, __hxgodotGdClass);\n";
	}
	source += "\t}\n";

	const bool native_constructible = p_base.begins_with("godot.");
	if (native_constructible) {
		const HaxeFunctionInfo *initializer = nullptr;
		for (const HaxeFunctionInfo &function : p_functions) {
			if (function.name == "_init") {
				initializer = &function;
				break;
			}
		}
		String signature;
		String args_expr = "[";
		if (initializer != nullptr) {
			Vector<String> parameter_names;
			HashSet<String> used_parameters;
			for (int i = 0; i < initializer->arguments.size(); i++) {
				const HaxeArgumentInfo &argument = initializer->arguments[i];
				String parameter_name = haxe_safe_ident(argument.name);
				while (used_parameters.has(parameter_name)) {
					parameter_name += "_";
				}
				used_parameters.insert(parameter_name);
				parameter_names.push_back(parameter_name);
				String parameter = parameter_name + ":" + argument.type;
				if (argument.optional) {
					parameter = "?" + parameter;
				}
				signature += (i == 0 ? "" : ", ") + parameter;
			}
			for (int i = 0; i < parameter_names.size(); i++) {
				args_expr += (i == 0 ? "" : ", ") + parameter_names[i];
			}
		}
		args_expr += "]";
		source += "\n\tpublic function new(" + signature + "):Void {\n";
		source += "\t\tsuper(hxgodot.NativeObject.SCRIPT_SENTINEL);\n";
		source += "\t\tif (__hxgodotId.length > 0) {\n";
		source += "\t\t\treturn;\n";
		source += "\t\t}\n";
		if (p_inner_path.is_empty()) {
			source += "\t\thxgodot.NativeObject.createScriptWrapper(this, __hxgodotGdPath, " + args_expr + ");\n";
		} else {
			source += "\t\thxgodot.NativeObject.createInnerScriptWrapper(this, __hxgodotGdPath, __hxgodotGdClass, " + args_expr + ");\n";
		}
		source += "\t}\n";
	}

	for (const HaxeFunctionInfo &function : p_functions) {
		String name = function.name;
		String haxe_name = haxe_safe_ident(name);
		if (name.is_empty() || r_reserved.has(haxe_name)) {
			continue;
		}
		if (native_constructible && name == "_init") {
			continue; // The constructor above runs `_init`.
		}
		r_reserved.insert(haxe_name);
		r_reserved.insert("get_" + haxe_name);
		r_reserved.insert("set_" + haxe_name);

		String signature;
		bool has_optional = false;
		Vector<String> parameter_names;
		HashSet<String> used_parameters;
		for (int i = 0; i < function.arguments.size(); i++) {
			const HaxeArgumentInfo &argument = function.arguments[i];
			String parameter_name = haxe_safe_ident(argument.name);
			while (used_parameters.has(parameter_name)) {
				parameter_name += "_";
			}
			used_parameters.insert(parameter_name);
			parameter_names.push_back(parameter_name);
			String parameter = parameter_name + ":" + argument.type;
			if (argument.optional) {
				parameter = "?" + parameter;
				has_optional = true;
			}
			signature += (i == 0 ? "" : ", ") + parameter;
		}
		String return_type = function.return_type.is_empty() ? String("Void") : function.return_type;
		const bool coroutine = function.is_coroutine;
		String haxe_return_type = coroutine ? "hxgodot.Future<" + (return_type == "Void" ? String("Dynamic") : return_type) + ">" : return_type;

		String arguments_expr = "[";
		for (int i = 0; i < parameter_names.size(); i++) {
			arguments_expr += (i == 0 ? "" : ", ") + parameter_names[i];
		}
		arguments_expr += "]";

		source += "\n\tpublic ";
		if (function.is_static) {
			source += "static ";
		}
		source += "function " + haxe_name + "(" + signature + "):" + haxe_return_type + " {\n";
		if (has_optional) {
			source += "\t\tvar __args:Array<Dynamic> = " + arguments_expr + ";\n";
			source += "\t\twhile (__args.length > 0 && __args[__args.length - 1] == null) {\n";
			source += "\t\t\t__args.pop();\n";
			source += "\t\t}\n";
			arguments_expr = "__args";
		}
		String receiver = function.is_static ? "__hxgodotScript().__hxgodotId" : "__hxgodotId";
		const String call = "hxgodot.Native.call(" + receiver + ", \"" + name + "\", " + arguments_expr + ")";
		if (coroutine) {
			source += "\t\treturn hxgodot.Coroutine.toFuture(" + call + ");\n";
		} else if (return_type == "Void") {
			source += "\t\t" + call + ";\n";
		} else {
			source += "\t\treturn cast " + call + ";\n";
		}
		source += "\t}\n";
	}

	for (const HaxeMemberInfo &member : p_variables) {
		String name = member.name;
		String haxe_name = haxe_safe_ident(name);
		if (name.is_empty() || r_reserved.has(haxe_name)) {
			continue;
		}
		r_reserved.insert(haxe_name);
		r_reserved.insert("get_" + haxe_name);
		r_reserved.insert("set_" + haxe_name);
		String type = member.type.is_empty() ? String("Dynamic") : member.type;

		if (member.is_static) {
			source += "\n\t/** `" + name + "` of the GDScript class. */\n";
			source += member.constant
					? "\tpublic static var " + haxe_name + "(get, never):" + type + ";\n"
					: "\tpublic static var " + haxe_name + "(get, set):" + type + ";\n";
			source += "\t@:noCompletion static function get_" + haxe_name + "():" + type + " {\n";
			source += "\t\treturn cast hxgodot.Native.getProperty(__hxgodotScript().__hxgodotId, \"" + name + "\");\n";
			source += "\t}\n";
			if (!member.constant) {
				source += "\t@:noCompletion static function set_" + haxe_name + "(value:" + type + "):" + type + " {\n";
				source += "\t\thxgodot.Native.setProperty(__hxgodotScript().__hxgodotId, \"" + name + "\", value);\n";
				source += "\t\treturn value;\n";
				source += "\t}\n";
			}
			continue;
		}

		source += "\n\t/** `" + name + "` of the GDScript instance. */\n";
		source += "\tpublic var " + haxe_name + "(get, set):" + type + ";\n";
		source += "\t@:noCompletion function get_" + haxe_name + "():" + type + " {\n";
		if (type == "godot.Signal") {
			source += "\t\treturn hxSignal(\"" + name + "\");\n";
		} else {
			source += "\t\treturn cast hxgodot.Native.getProperty(__hxgodotId, \"" + name + "\");\n";
		}
		source += "\t}\n";
		source += "\t@:noCompletion function set_" + haxe_name + "(value:" + type + "):" + type + " {\n";
		source += "\t\thxgodot.Native.setProperty(__hxgodotId, \"" + name + "\", value);\n";
		source += "\t\treturn value;\n";
		source += "\t}\n";
	}

	source += "}\n";
	return source;
}

} //namespace

String generate_gdscript_stub(const HaxeGDScriptEntry &p_entry, const HaxeClassInfo &p_info, const HashSet<String> &p_reserved) {
	String source;
	source += "// Generated by the Haxe Godot module from the GDScript class `" + p_entry.name + "`.\n";
	source += "// Do not edit: it is regenerated from the project's GDScript sources.\n";
	source += "\n";
	HashSet<String> type_names;
	type_names.insert(p_entry.name);
	for (const HaxeEnumInfo &enum_info : p_info.enums) {
		type_names.insert(enum_info.name);
		source += gdscript_enum_block(enum_info, enum_info.name);
	}
	for (const HaxeInnerClassInfo &inner : p_info.inner_classes) {
		type_names.insert(inner.name);
	}
	for (const HaxeInnerClassInfo &inner : p_info.inner_classes) {
		for (const HaxeEnumInfo &enum_info : inner.enums) {
			String enum_name = enum_info.name;
			if (type_names.has(enum_name)) {
				enum_name = inner.name + "_" + enum_name;
				while (type_names.has(enum_name)) {
					enum_name += "_";
				}
			}
			type_names.insert(enum_name);
			source += gdscript_enum_block(enum_info, enum_name);
		}
	}
	HashSet<String> reserved(p_reserved);
	source += generate_gdscript_class(p_entry, p_entry.name, p_entry.stub_base, String(), p_info.functions, p_info.variables, reserved);
	for (const HaxeInnerClassInfo &inner : p_info.inner_classes) {
		HashSet<String> inner_reserved(p_reserved);
		reserve_inner_class_base_members(inner.declared_base, p_entry, p_info, inner_reserved);
		source += "\n";
		source += generate_gdscript_class(p_entry, inner.name, resolve_inner_class_base(inner.declared_base, p_entry, p_info), inner.path, inner.functions, inner.variables, inner_reserved);
	}
	return source;
}
