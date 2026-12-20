/**************************************************************************/
/*  test_haxe.h                                                           */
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

#include "../haxe_audio_stream.h"
#include "../haxe_build.h"
#include "../haxe_completion.h"
#include "../haxe_elf.h"
#include "../haxe_gdscript.h"
#include "../haxe_language.h"
#include "../haxe_library_index.h"
#include "../haxe_project.h"
#include "../haxe_runtime.h"
#include "../haxe_script.h"
#include "../haxe_source.h"
#include "../haxe_stdlib.h"
#ifdef TOOLS_ENABLED
#include "../editor/haxe_editor_plugin.h"

#include "core/io/asset_library.h"
#endif
#include "../haxe_support.h"
#include "../haxe_value.h"

#ifdef TOOLS_ENABLED
#include "../editor/haxe_export_plugin.h"
#include "../editor/haxe_highlighter.h"

#include "core/io/zip_io.h"
#include "editor/settings/editor_settings.h"
#include "scene/gui/text_edit.h"
#endif

#include "test_haxe_utils.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/object/script_language.h"
#include "core/os/os.h"
#include "core/templates/hash_set.h"
#include "core/templates/local_vector.h"
#include "core/variant/variant.h"
#include "scene/main/node.h"
#include "servers/audio/audio_stream.h"
#include "tests/test_macros.h"

namespace TestHaxe {

TEST_CASE("[Modules][Haxe] script metadata is derived from the source") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"\n"
			"import godot.Node2D;\n"
			"\n"
			"@:tool\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 120.0;\n"
			"\t@:export var health:Int = 100;\n"
			"\tvar hidden:Bool = false;\n"
			"\n"
			"\toverride public function _ready():Void {\n"
			"\t}\n"
			"\n"
			"\tstatic public function create(count:Int, label:String):Probe {\n"
			"\t\treturn null;\n"
			"\t}\n"
			"}\n");

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(path, info));
	CHECK(info.name == "Probe");
	CHECK(info.package == "game");
	CHECK(info.fq_name == "game.Probe");
	CHECK(info.base == "Node2D");
	CHECK(info.is_tool);
	CHECK_FALSE(info.is_abstract);

	REQUIRE(info.members.size() == 2);
	CHECK(info.members[0].name == "speed");
	CHECK(info.members[0].type == "Float");
	CHECK(info.members[0].exported);
	CHECK(info.members[1].name == "health");
	CHECK(info.members[1].type == "Int");

	const HaxeFunctionInfo *ready = info.find_function("_ready");
	REQUIRE(ready != nullptr);
	CHECK_FALSE(ready->is_static);

	const HaxeFunctionInfo *create = info.find_function("create");
	REQUIRE(create != nullptr);
	CHECK(create->is_static);
	CHECK(create->return_type == "Probe");
	REQUIRE(create->arguments.size() == 2);
	CHECK(create->arguments[0].name == "count");
	CHECK(create->arguments[0].type == "Int");
	CHECK(create->arguments[1].name == "label");
	CHECK(create->arguments[1].type == "String");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] doc comments describe the declaration below them") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Documented.hx",
			"/** Moves the actor around the level. */\n"
			"class Documented extends Node2D {\n"
			"\t/** Pixels per second. */\n"
			"\t@:export var speed:Float = 120.0;\n"
			"\n"
			"\t/** Leaves the node untouched when it is already there. */\n"
			"\tpublic function arrive():Void {\n"
			"\t}\n"
			"\n"
			"\t@:export var undocumented:Int = 1;\n"
			"}\n");

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(path, info));
	CHECK(info.doc == "Moves the actor around the level.");
	REQUIRE(info.members.size() == 2);
	CHECK(info.members[0].doc == "Pixels per second.");
	CHECK(info.members[1].doc.is_empty());

	const HaxeFunctionInfo *arrive = info.find_function("arrive");
	REQUIRE(arrive != nullptr);
	CHECK(arrive->doc == "Leaves the node untouched when it is already there.");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a helper file is not reported as a broken script") {
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);

	const String dir = make_scratch_dir();
	const String helpers_path = write_source(dir, "Helpers.hx",
			"package game;\n"
			"\n"
			"class Helpers {\n"
			"\tpublic static function clamp01(value:Float):Float {\n"
			"\t\treturn value < 0 ? 0 : (value > 1 ? 1 : value);\n"
			"\t}\n"
			"}\n"
			"\n"
			"enum Mode {\n"
			"\tIdle;\n"
			"\tRun;\n"
			"}\n");

	List<String> functions;
	List<ScriptLanguage::ScriptError> errors;
	const String helpers_source = FileAccess::get_file_as_string(helpers_path);
	CHECK(language->validate(helpers_source, helpers_path, &functions, &errors, nullptr, nullptr));
	CHECK(errors.is_empty());

	const String library_path = write_source(dir, "Library.hx",
			"class Library extends hxbit.Serializable {\n"
			"}\n");
	List<ScriptLanguage::ScriptError> library_errors;
	CHECK(language->validate(FileAccess::get_file_as_string(library_path), library_path, &functions, &library_errors, nullptr, nullptr));
	CHECK(library_errors.is_empty());

	Ref<HaxeScript> helpers;
	helpers.instantiate();
	REQUIRE(helpers->load_source_code(helpers_path) == OK);
	CHECK_FALSE(helpers->is_valid());
	CHECK_FALSE(helpers->can_instantiate());

	Ref<HaxeScript> library;
	library.instantiate();
	REQUIRE(library->load_source_code(library_path) == OK);
	CHECK_FALSE(library->is_valid());
	CHECK_FALSE(library->can_instantiate());

	List<ScriptLanguage::ScriptError> embedded_errors;
	CHECK_FALSE(language->validate("class Embedded {\n}\n", "res://scene.tscn::HaxeScript_1", &functions, &embedded_errors, nullptr, nullptr));
	REQUIRE_FALSE(embedded_errors.is_empty());
	CHECK(embedded_errors.front()->get().message.contains("cannot be embedded"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an empty .hx file is a valid, editable module") {
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);

	const String dir = make_scratch_dir();

	const String empty_path = write_source(dir, "Created.hx", "");
	List<String> functions;
	List<ScriptLanguage::ScriptError> empty_errors;
	CHECK(language->validate("", empty_path, &functions, &empty_errors, nullptr, nullptr));
	CHECK(empty_errors.is_empty());

	Ref<HaxeScript> empty;
	empty.instantiate();
	REQUIRE(empty->load_source_code(empty_path) == OK);
	CHECK(empty->is_valid());
	CHECK_FALSE(empty->can_instantiate());

	const String header_path = write_source(dir, "Header.hx",
			"package game;\n"
			"import godot.Node2D;\n");
	List<ScriptLanguage::ScriptError> header_errors;
	CHECK(language->validate(FileAccess::get_file_as_string(header_path), header_path, &functions, &header_errors, nullptr, nullptr));
	CHECK(header_errors.is_empty());
	Ref<HaxeScript> header;
	header.instantiate();
	REQUIRE(header->load_source_code(header_path) == OK);
	CHECK(header->is_valid());

	const String broken_path = write_source(dir, "Broken.hx", "var stray = 1;\n");
	List<ScriptLanguage::ScriptError> broken_errors;
	CHECK_FALSE(language->validate("var stray = 1;\n", broken_path, &functions, &broken_errors, nullptr, nullptr));
	REQUIRE_FALSE(broken_errors.is_empty());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] @:tool controls instantiation while scripting is off") {
	const String dir = make_scratch_dir();
	const String plain_path = write_source(dir, "Plain.hx",
			"import godot.Node2D;\n"
			"class Plain extends Node2D {\n"
			"\tstatic public function create():Plain {\n"
			"\t\treturn null;\n"
			"\t}\n"
			"}\n");
	const String tool_path = write_source(dir, "Tool.hx",
			"import godot.Node2D;\n"
			"@:tool\n"
			"class Tool extends Node2D {\n"
			"}\n");

	Ref<HaxeScript> plain;
	plain.instantiate();
	REQUIRE(plain->load_source_code(plain_path) == OK);
	Ref<HaxeScript> tool;
	tool.instantiate();
	REQUIRE(tool->load_source_code(tool_path) == OK);

	REQUIRE(plain->is_valid());
	REQUIRE(tool->is_valid());
	CHECK_FALSE(plain->is_tool());
	CHECK(tool->is_tool());
	CHECK(plain->has_static_method("create"));

#ifdef TOOLS_ENABLED
	const bool was_enabled = ScriptServer::is_scripting_enabled();

	ScriptServer::set_scripting_enabled(false);
	CHECK_FALSE(plain->can_instantiate());
	CHECK(tool->can_instantiate());

	ScriptServer::set_scripting_enabled(true);
	CHECK(plain->can_instantiate());
	CHECK(tool->can_instantiate());

	ScriptServer::set_scripting_enabled(was_enabled);
#endif

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] completion lists engine members for a typed receiver") {
	const String code = "import godot.Vector2;\n"
						"class Probe {\n"
						"\tfunction f() {\n"
						"\t\tvar v:Vector2;\n"
						"\t\tv." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n";

	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;
	REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(force);

	HashSet<String> names;
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		names.insert(option.display);
	}
	CHECK(names.has("x"));
	CHECK(names.has("y"));
	CHECK(names.has("normalized"));
	CHECK(names.has("distance_to"));
}

TEST_CASE("[Modules][Haxe] a call hint names the arguments of a project function") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\tfunction play(file:String, volume:Float):Bool {\n"
			"\t\treturn true;\n"
			"\t}\n"
			"\tfunction run():Void {\n"
			"\t\tself.play(0);\n"
			"\t}\n"
			"}\n");
	SourceDirScope scope(dir);
	const String marker = String::chr(0xFFFF);

	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;

	const String first = "package game;\nimport godot.Node2D;\nclass Probe extends Node2D {\n"
						 "\tfunction play(file:String, volume:Float):Bool {\n\t\treturn true;\n\t}\n"
						 "\tfunction run():Void {\n\t\tself.play(" +
			marker + ");\n\t}\n}\n";
	REQUIRE(haxe_complete_code(first, path, nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "Bool play(" + marker + "file: String" + marker + ", volume: Float)");

	options.clear();
	const String second = "package game;\nimport godot.Node2D;\nclass Probe extends Node2D {\n"
						  "\tfunction play(file:String, volume:Float):Bool {\n\t\treturn true;\n\t}\n"
						  "\tfunction run():Void {\n\t\tself.play(\"x\", " +
			marker + ");\n\t}\n}\n";
	REQUIRE(haxe_complete_code(second, path, nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "Bool play(file: String, " + marker + "volume: Float" + marker + ")");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a call hint names the arguments of an engine method") {
	const String marker = String::chr(0xFFFF);
	const String header = "import godot.Vector2;\nclass Probe {\n\tfunction f() {\n\t\tvar v:Vector2;\n\t\t";
	const String footer = ";\n\t}\n}\n";

	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;

	REQUIRE(haxe_complete_code(header + "v.rotated(" + marker + ")" + footer, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "godot.Vector2 rotated(" + marker + "angle: Float" + marker + ")");

	options.clear();
	REQUIRE(haxe_complete_code(header + "v.move_toward(v, " + marker + ")" + footer, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "godot.Vector2 move_toward(to: godot.Vector2, " + marker + "delta: Float" + marker + ")");
}

TEST_CASE("[Modules][Haxe] a call hint marks a vararg rest argument") {
	const String marker = String::chr(0xFFFF);
	const String header = "import godot.Node;\nclass Probe {\n\tfunction f() {\n\t\tvar n:Node;\n\t\t";
	const String footer = ";\n\t}\n}\n";

	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;

	REQUIRE(haxe_complete_code(header + "n.call(" + marker + ")" + footer, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "Dynamic call(" + marker + "method: String" + marker + ", ...args: Array)");

	options.clear();
	REQUIRE(haxe_complete_code(header + "n.call(\"x\", " + marker + ")" + footer, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint == "Dynamic call(method: String, " + marker + "...args: Array" + marker + ")");
}

TEST_CASE("[Modules][Haxe] no call hint outside a call") {
	const String marker = String::chr(0xFFFF);
	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;

	REQUIRE(haxe_complete_code("class Probe {\n\tvar x = " + marker + ";\n}\n", String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint.is_empty());

	options.clear();
	REQUIRE(haxe_complete_code("class Probe {\n\tvar s = \"(\";\n\tvar y = 1" + marker + ";\n}\n", String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint.is_empty());

	options.clear();
	REQUIRE(haxe_complete_code("class Probe {\n\tfunction f(a:" + marker + "Int) {\n\t}\n}\n", String(), nullptr, &options, force, call_hint) == OK);
	CHECK(call_hint.is_empty());
}

TEST_CASE("[Modules][Haxe] lookup resolves an engine class member") {
	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("Vector2.", "distance_to", String(), nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS_METHOD);
	CHECK(result.class_name == "Vector2");
	CHECK(result.class_member == "distance_to");
}

TEST_CASE("[Modules][Haxe] import lines complete engine types") {
	const String code = "package game;\n"
						"import godot.No" +
			String::chr(0xFFFF) + ";\n"
								  "\n"
								  "class Probe extends Node {\n"
								  "}\n";

	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;
	REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(force);

	HashSet<String> names;
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		names.insert(option.display);
	}
	CHECK(names.has("Node"));
	CHECK(names.has("Node2D"));
	CHECK(names.has("Node3D"));
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		CHECK_FALSE(option.insert_text.contains("."));
	}
}

TEST_CASE("[Modules][Haxe] AssetLibrary completes through the engine API index") {
	const String marker = String::chr(0xFFFF);
	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;

	{
		const String code = "class Probe {\n"
							"\tvar x: AssetLib" +
				marker + ";\n"
						 "}\n";
		REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);
		HashSet<String> names;
		for (const ScriptLanguage::CodeCompletionOption &option : options) {
			names.insert(option.display);
		}
		CHECK(names.has("AssetLibrary"));
	}

	{
		options.clear();
		const String code = "class Probe {\n"
							"\tfunction f() {\n"
							"\t\tAssetLibrary." +
				marker + "\n"
						 "\t}\n"
						 "}\n";
		REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);
		HashSet<String> names;
		for (const ScriptLanguage::CodeCompletionOption &option : options) {
			names.insert(option.display);
		}
		CHECK(names.has("instance"));
		CHECK(names.has("singleton"));
	}

	{
		options.clear();
		const String code = "class Probe {\n"
							"\tfunction f() {\n"
							"\t\tAssetLibrary.instance()." +
				marker + "\n"
						 "\t}\n"
						 "}\n";
		REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);
		HashSet<String> names;
		for (const ScriptLanguage::CodeCompletionOption &option : options) {
			names.insert(option.display);
		}
		CHECK(names.has("register_path"));
		CHECK(names.has("import_async"));
		CHECK(names.has("load"));
	}
}

TEST_CASE("[Modules][Haxe] a package import offers the package root first") {
	const String code = "import " + String::chr(0xFFFF) + "\n";
	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;
	REQUIRE(haxe_complete_code(code, String(), nullptr, &options, force, call_hint) == OK);

	HashSet<String> names;
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		names.insert(option.display);
	}
	CHECK(names.has("godot"));
	CHECK(names.has("hxgodot"));
}

TEST_CASE("[Modules][Haxe] extraParams.hxml becomes compiler arguments") {
	const Vector<String> arguments = HaxeBuild::parse_extra_params(
			"# a comment\n"
			"--macro keep('IntIterator')\n"
			"-lib oldlib\n"
			"-cp relative/path\n"
			"-D feature=on\n"
			"--macro hscript.macros.AbstractHandler.init()\n");
	REQUIRE(arguments.size() == 6);
	CHECK(arguments[0] == "--macro");
	CHECK(arguments[1] == "keep('IntIterator')");
	CHECK(arguments[2] == "-D");
	CHECK(arguments[3] == "feature=on");
	CHECK(arguments[4] == "--macro");
	CHECK(arguments[5] == "hscript.macros.AbstractHandler.init()");

	const Vector<String> quoted = HaxeBuild::parse_extra_params("-D \"greeting=hello world\"\n--macro keep('IntIterator')\n");
	REQUIRE(quoted.size() == 4);
	CHECK(quoted[0] == "-D");
	CHECK(quoted[1] == "greeting=hello world");
	CHECK(quoted[2] == "--macro");
	CHECK(quoted[3] == "keep('IntIterator')");
}

TEST_CASE("[Modules][Haxe] extra arguments split the option from its value") {
	const Vector<String> normalized = HaxeBuild::normalize_extra_arguments({
			"--macro keep('IntIterator')",
			"  -D feature=on  ",
			"-D ",
			"--macro hscript.macros.AbstractHandler.init()",
			"--macro \"x('quoted', 1)\"",
			"   ",
	});
	REQUIRE(normalized.size() == 9);
	CHECK(normalized[0] == "--macro");
	CHECK(normalized[1] == "keep('IntIterator')");
	CHECK(normalized[2] == "-D");
	CHECK(normalized[3] == "feature=on");
	CHECK(normalized[4] == "-D");
	CHECK(normalized[5] == "--macro");
	CHECK(normalized[6] == "hscript.macros.AbstractHandler.init()");
	CHECK(normalized[7] == "--macro");
	CHECK(normalized[8] == "x('quoted', 1)");
}

TEST_CASE("[Modules][Haxe] compiler arguments round-trip through an hxml file") {
	const Vector<String> original = {
		"-cp",
		"/project/source",
		"-main",
		"game.Main",
		"-D",
		"hxgodot_editor",
		"--macro",
		"haxe.macro.Compiler.define(\"libhxcpp\",\"6.0.0\")",
		"--macro",
		"addGlobalMetadata('mylib.BaseThing', '@:keep', true, false, true)",
		"-D",
		"feature=on",
	};
	List<String> arguments;
	for (const String &argument : original) {
		arguments.push_back(argument);
	}

	const String hxml = HaxeBuild::serialize_hxml_arguments(arguments);
	CHECK(hxml.contains("haxe.macro.Compiler.define(\"libhxcpp\",\"6.0.0\")\n"));
	CHECK(hxml.contains("--macro addGlobalMetadata('mylib.BaseThing', '@:keep', true, false, true)\n"));

	Vector<String> read_back;
	for (const String &line : hxml.split("\n")) {
		if (line.is_empty()) {
			continue;
		}
		const int space = line.find_char(' ');
		if (space < 0) {
			read_back.push_back(line);
		} else {
			read_back.push_back(line.substr(0, space));
			read_back.push_back(line.substr(space + 1));
		}
	}
	REQUIRE(read_back.size() == original.size());
	for (int i = 0; i < original.size(); i++) {
		CHECK(read_back[i] == original[i]);
	}
}

TEST_CASE("[Modules][Haxe] the boot class routes trace to the engine log") {
	const String boot = HaxeBuild::generate_boot_class({});
	CHECK(boot.contains("haxe.Log.trace = function"));
	CHECK(boot.contains("hxgodot.Native.log(0, haxe.Log.formatOutput(value, infos))"));
}

TEST_CASE("[Modules][Haxe] the boot class references the attachable library classes") {
	HaxeClassInfo project_class;
	project_class.valid = true;
	project_class.name = "Thing";
	project_class.fq_name = "game.Thing";
	HaxeClassInfo abstract_class;
	abstract_class.valid = true;
	abstract_class.name = "Shape";
	abstract_class.fq_name = "game.Shape";
	abstract_class.is_abstract = true;

	const Vector<String> library_classes = { "mylib.Thing", "hxvlc.godot.Video" };
	const String boot = HaxeBuild::generate_boot_class({ project_class, abstract_class }, library_classes);
	CHECK(boot.contains("\t\tgame.Thing,\n"));
	CHECK(boot.count("mylib.Thing") == 1);
	CHECK(boot.contains("\t\thxvlc.godot.Video,\n"));
	CHECK_FALSE(boot.contains("game.Shape"));
	CHECK_FALSE(boot.contains("mylib.BaseThing"));
}

TEST_CASE("[Modules][Haxe] the toolchain host API version is read from its header") {
	const String dir = make_scratch_dir();
	CHECK(HaxeBuild::read_toolchain_abi_version(dir.path_join("missing")) == -1);

	(void)write_source(dir, "hxgodot_abi.h",
			"/* a comment mentioning HXGODOT_ABI_VERSION 99 */\n"
			"#define HXGODOT_ABI_VERSION 7\n"
			"#define HXGODOT_ABI_VERSION_EXTRA\n");
	CHECK(HaxeBuild::read_toolchain_abi_version(dir) == 7);

	(void)write_source(dir, "hxgodot_abi.h", "#define SOMETHING_ELSE 1\n");
	CHECK(HaxeBuild::read_toolchain_abi_version(dir) == -1);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an incomplete hxcpp tree is named before hxcpp runs") {
	const String dir = make_scratch_dir();
	DirAccess::make_dir_recursive_absolute(dir.path_join("include"));
	DirAccess::make_dir_recursive_absolute(dir.path_join("toolchain"));
	(void)write_source(dir.path_join("include"), "present.hpp", "// present\n");
	(void)write_source(dir.path_join("toolchain"), "haxe-target.xml",
			"<xml>\n"
			"  <files id=\"hxcpp-depends\">\n"
			"    <depend name=\"${HXCPP}/include/present.hpp\"/>\n"
			"    <depend name=\"${HXCPP}/include/missing.hpp\"/>\n"
			"    <depend name=\"${HXCPP}/include/later.hpp\" if=\"OPTIONAL\"/>\n"
			"    <depend name=\"${OTHER}/include/elsewhere.hpp\"/>\n"
			"    <depend name=\"${HXCPP}/toolchain/${toolchain}.xml\"/>\n"
			"  </files>\n"
			"</xml>\n");

	const Vector<String> missing = HaxeBuild::missing_hxcpp_toolchain_files(dir);
	REQUIRE(missing.size() == 1);
	CHECK(missing[0] == dir.path_join("include").path_join("missing.hpp"));

	CHECK(HaxeBuild::missing_hxcpp_toolchain_files(dir.path_join("absent")).is_empty());
	(void)write_source(dir.path_join("include"), "missing.hpp", "// now present\n");
	CHECK(HaxeBuild::missing_hxcpp_toolchain_files(dir).is_empty());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a library reports the host API version it was built for") {
	CHECK(HaxeRuntime::library_abi_from_info("abi=4\nruntime=hxcpp\nbuilt=Nov 21 2026\n") == "4");
	CHECK(HaxeRuntime::library_abi_from_info("runtime=hxcpp\nabi=12\n") == "12");
	CHECK(HaxeRuntime::library_abi_from_info("runtime=hxcpp\n") == "");
	CHECK(HaxeRuntime::library_abi_from_info("") == "");
}

TEST_CASE("[Modules][Haxe] the host API streams files through the engine file system") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "stream.bin", "0123456789");

	int64_t size = -1;
	const int64_t handle = HaxeRuntime::host_file_open(path.utf8().get_data(), &size);
	REQUIRE(handle > 0);
	CHECK(size == 10);
	CHECK(HaxeRuntime::host_file_size(handle) == 10);

	char buffer[8] = {};
	CHECK(HaxeRuntime::host_file_read(handle, buffer, 4) == 4);
	CHECK(String::utf8(buffer, 4) == "0123");

	CHECK(HaxeRuntime::host_file_read(handle, buffer, 2) == 2);
	CHECK(String::utf8(buffer, 2) == "45");

	CHECK(HaxeRuntime::host_file_seek(handle, 8) == 0);
	CHECK(HaxeRuntime::host_file_read(handle, buffer, 8) == 2);
	CHECK(String::utf8(buffer, 2) == "89");
	CHECK(HaxeRuntime::host_file_read(handle, buffer, 4) == 0);

	HaxeRuntime::host_file_close(handle);
	CHECK(HaxeRuntime::host_file_size(handle) == -1);
	CHECK(HaxeRuntime::host_file_read(handle, buffer, 4) < 0);
	CHECK(HaxeRuntime::host_file_seek(handle, 0) < 0);

	int64_t missing_size = 0;
	CHECK(HaxeRuntime::host_file_open(dir.path_join("missing.bin").utf8().get_data(), &missing_size) == 0);
	CHECK(HaxeRuntime::host_file_open(nullptr, nullptr) == 0);
	CHECK(HaxeRuntime::host_file_read(handle, nullptr, 4) < 0);
	CHECK(HaxeRuntime::host_file_seek(handle, -1) < 0);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] qualified receivers complete project and engine members") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Probe.hx",
			"package game;\n"
			"\n"
			"import godot.Node2D;\n"
			"\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 1.0;\n"
			"\tvar hidden:Bool = false;\n"
			"\tstatic var instances:Int = 0;\n"
			"\n"
			"\tpublic function run():Void {\n"
			"\t}\n"
			"\n"
			"\tstatic public function create():Probe {\n"
			"\t\treturn null;\n"
			"\t}\n"
			"}\n");
	SourceDirScope scope(dir);

	const HashSet<String> project = completion_names(
			"class Other {\n"
			"\tfunction f() {\n"
			"\t\tgame.Probe." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n");
	CHECK(project.has("instances"));
	CHECK(project.has("create"));
	CHECK_FALSE(project.has("speed"));
	CHECK_FALSE(project.has("hidden"));
	CHECK_FALSE(project.has("run"));

	const HashSet<String> engine = completion_names(
			"class Other {\n"
			"\tfunction f() {\n"
			"\t\tgodot.Node2D." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n");
	CHECK_FALSE(engine.has("position"));
	CHECK_FALSE(engine.has("add_child"));
	CHECK(engine.has("print_orphan_nodes"));

	const HashSet<String> instance = completion_names(
			"class Other {\n"
			"\tfunction f() {\n"
			"\t\tself." +
					String::chr(0xFFFF) + "\n"
										  "\t}\n"
										  "}\n",
			path);
	CHECK(instance.has("position"));
	CHECK(instance.has("add_child"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] completion offers declared variables and project packages") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Probe.hx",
			"package game;\n"
			"\n"
			"import godot.Node2D;\n"
			"\n"
			"class Probe extends Node2D {\n"
			"\tvar hidden:Bool = false;\n"
			"\n"
			"\tfunction f() {\n"
			"\t}\n"
			"}\n");
	SourceDirScope scope(dir);

	const HashSet<String> names = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\tvar hidden:Bool = false;\n"
			"\tfunction f() {\n"
			"\t\thi" +
					String::chr(0xFFFF) + "\n"
										  "\t}\n"
										  "}\n",
			path);
	CHECK(names.has("hidden"));

	const HashSet<String> imports = completion_names("import " + String::chr(0xFFFF) + "\n");
	CHECK(imports.has("game"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] imports offer secondary types and sub-packages") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n"
			"class Maina {\n"
			"\tstatic public function salam():Void {\n"
			"\t}\n"
			"}\n");
	(void)write_source(dir.path_join("game").path_join("sub"), "Thing.hx",
			"package game.sub;\n"
			"class Thing {\n"
			"}\n");
	SourceDirScope scope(dir);

	const HashSet<String> secondary = completion_names("import game.Main.Ma" + String::chr(0xFFFF) + "\n");
	CHECK(secondary.has("Maina"));

	const HashSet<String> sub = completion_names("import game." + String::chr(0xFFFF) + "\n");
	CHECK(sub.has("sub"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] secondary types complete their own members") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.GD;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\toverride public function _ready():Void {\n"
			"\t\tMaina.salam();\n"
			"\t}\n"
			"}\n"
			"class Maina {\n"
			"\tpublic static var greeting:String = \"hi\";\n"
			"\tpublic static function salam():Void {\n"
			"\t}\n"
			"\tpublic function whisper():Void {\n"
			"\t}\n"
			"}\n");
	SourceDirScope scope(dir);

	const HashSet<String> members = completion_names(
			"package game;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tMaina." +
					String::chr(0xFFFF) + "\n"
										  "\t}\n"
										  "}\n",
			path);
	CHECK(members.has("salam"));
	CHECK(members.has("greeting"));
	CHECK_FALSE(members.has("whisper"));

	const HashSet<String> qualified = completion_names(
			"package game;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tgame.Main.Maina." +
					String::chr(0xFFFF) + "\n"
										  "\t}\n"
										  "}\n",
			path);
	CHECK(qualified.has("salam"));

	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("Maina", "Maina", path, nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS);
	CHECK(result.script_path == path);
	CHECK(result.location >= 9);

	const HashSet<String> scope_names = completion_names(
			"package game;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tMai" +
					String::chr(0xFFFF) + "\n"
										  "\t}\n"
										  "}\n",
			path);
	CHECK(scope_names.has("Maina"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] exported members are inherited from base scripts") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Base.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"}\n");
	const String child_path = write_source(dir.path_join("game"), "Child.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"import game.Base;\n"
			"class Child extends Base {\n"
			"\t@:export var speed:Float = 3.0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> child;
	child.instantiate();
	REQUIRE(child->load_source_code(child_path) == OK);

	List<PropertyInfo> properties;
	child->get_script_property_list(&properties);
	HashSet<String> names;
	for (const PropertyInfo &property : properties) {
		names.insert(property.name);
	}
	CHECK(names.has("speed"));
	CHECK(names.has("health"));

	Variant value;
	CHECK(child->get_property_default_value("health", value));
	CHECK((int)value == 25);
	CHECK(child->get_member_line("health") > 0);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] @:getNode records the node path on the member") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "NodeUser.hx",
			"package game;\n"
			"import godot.Node;\n"
			"class NodeUser extends Node {\n"
			"\t@:getNode(\"Sprite2D\") var sprite:Sprite2D;\n"
			"\t@:getNode(\"%Audio\") var audio:AudioStreamPlayer;\n"
			"\tvar plain:Node;\n"
			"}\n");
	SourceDirScope scope(dir);

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(path, info));

	const HaxeMemberInfo *sprite = info.find_variable("sprite");
	REQUIRE(sprite != nullptr);
	CHECK_EQ(sprite->node_path, "Sprite2D");

	const HaxeMemberInfo *audio = info.find_variable("audio");
	REQUIRE(audio != nullptr);
	CHECK_EQ(audio->node_path, "%Audio");

	const HaxeMemberInfo *plain = info.find_variable("plain");
	REQUIRE(plain != nullptr);
	CHECK(plain->node_path.is_empty());

	remove_scratch_dir(dir);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][Haxe] a base script change refreshes dependent scripts") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Base.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"}\n");
	const String base_path = dir.path_join("game").path_join("Base.hx");
	const String child_path = write_source(dir.path_join("game"), "Child.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"import game.Base;\n"
			"class Child extends Base {\n"
			"\t@:export var speed:Float = 3.0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> base;
	base.instantiate();
	base->set_path(base_path, true);
	REQUIRE(base->is_valid());

	Ref<HaxeScript> child;
	child.instantiate();
	child->set_path(child_path, true);
	REQUIRE(child->is_valid());

	Node *node = memnew(Node);
	PlaceHolderScriptInstance *placeholder = child->placeholder_instance_create(node);
	REQUIRE(placeholder != nullptr);
	node->set_script_instance(placeholder);

	auto placeholder_names = [&]() {
		List<PropertyInfo> properties;
		placeholder->get_property_list(&properties);
		HashSet<String> names;
		for (const PropertyInfo &property : properties) {
			names.insert(property.name);
		}
		return names;
	};

	const HashSet<String> before = placeholder_names();
	CHECK(before.has("speed"));
	CHECK(before.has("health"));
	CHECK_FALSE(before.has("armor"));

	(void)write_source(dir.path_join("game"), "Base.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"\t@:export var armor:Int = 5;\n"
			"}\n");
	REQUIRE(base->reload() == OK);

	const HashSet<String> after = placeholder_names();
	CHECK(after.has("speed"));
	CHECK(after.has("health"));
	CHECK(after.has("armor"));

	memdelete(node);
	remove_scratch_dir(dir);
}
#endif

TEST_CASE("[Modules][Haxe] exports update when the source changes") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 1.0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(path) == OK);

	{
		List<PropertyInfo> properties;
		script->get_script_property_list(&properties);
		HashSet<String> names;
		for (const PropertyInfo &property : properties) {
			names.insert(property.name);
		}
		CHECK(names.has("speed"));
		CHECK_FALSE(names.has("armor"));
	}

	script->set_source_code(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 1.0;\n"
			"\t@:export var armor:Int = 5;\n"
			"}\n");
	script->update_exports();

	{
		List<PropertyInfo> properties;
		script->get_script_property_list(&properties);
		HashSet<String> names;
		for (const PropertyInfo &property : properties) {
			names.insert(property.name);
		}
		CHECK(names.has("speed"));
		CHECK(names.has("armor"));
	}

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] @:globalClass controls the global class name") {
	const String dir = make_scratch_dir();
	const String global_path = write_source(dir, "Global.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"@:globalClass\n"
			"class Global extends Node2D {\n"
			"}\n");
	const String plain_path = write_source(dir, "Plain.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Plain extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);

	String base;
	String icon;
	CHECK(HaxeProject::get_global_class_name(global_path, &base, &icon) == "Global");
	CHECK(base == "Node2D");
	CHECK(icon.is_empty());

	base = String();
	icon = String();
	CHECK(HaxeProject::get_global_class_name(plain_path, &base, &icon).is_empty());
	CHECK(base == "Node2D");
	CHECK(icon.is_empty());

	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);
	CHECK(language->handles_global_class_type("Haxe"));
	CHECK(language->handles_global_class_type("HaxeScript"));
	CHECK_FALSE(language->handles_global_class_type("GDScript"));

	Ref<HaxeScript> global_script;
	global_script.instantiate();
	REQUIRE(global_script->load_source_code(global_path) == OK);
	CHECK(global_script->get_global_name() == StringName("Global"));

	Ref<HaxeScript> plain_script;
	plain_script.instantiate();
	REQUIRE(plain_script->load_source_code(plain_path) == OK);
	CHECK(plain_script->get_global_name() == StringName());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] completion lists the members of the hand written support classes") {
	const String qualified_code = "class Probe {\n"
								  "\tfunction f() {\n"
								  "\t\tgodot.GD." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n";
	{
		HashSet<String> names = completion_names(qualified_code);
		CHECK(names.has("print"));
		CHECK(names.has("print_rich"));
		CHECK(names.has("push_warning"));
	}

	const String imported_code = "import godot.GD;\n"
								 "class Probe {\n"
								 "\tfunction f() {\n"
								 "\t\tGD." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n";
	{
		HashSet<String> names = completion_names(imported_code);
		CHECK(names.has("print"));
		CHECK(names.has("sin"));
	}
}

TEST_CASE("[Modules][Haxe] @: completion offers the annotations of this module") {
	const String annotated_code = "class Probe {\n"
								  "\t@:" +
			String::chr(0xFFFF) + "\n"
								  "\tfunction f() {}\n"
								  "}\n";
	List<ScriptLanguage::CodeCompletionOption> options;
	bool force = false;
	String call_hint;
	REQUIRE(haxe_complete_code(annotated_code, String(), nullptr, &options, force, call_hint) == OK);
	CHECK(force);

	HashSet<String> names;
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		names.insert(option.display);
	}
	CHECK(names.has("export"));
	CHECK(names.has("signal"));
	CHECK(names.has("tool"));
	CHECK(names.has("globalClass"));
	CHECK(names.has("exportRange"));
	CHECK(names.has("inline"));
	CHECK(names.has("deprecated"));
	CHECK(names.has("keep"));
	CHECK_FALSE(names.has("onready"));
	CHECK_FALSE(names.has("warning_ignore"));

	const String bare_code = "class Probe {\n"
							 "\t@" +
			String::chr(0xFFFF) + "\n"
								  "\tfunction f() {}\n"
								  "}\n";
	options.clear();
	REQUIRE(haxe_complete_code(bare_code, String(), nullptr, &options, force, call_hint) == OK);
	bool found = false;
	for (const ScriptLanguage::CodeCompletionOption &option : options) {
		if (option.display == "@:export") {
			CHECK(option.insert_text == ":export");
			found = true;
		}
	}
	CHECK(found);
}

TEST_CASE("[Modules][Haxe] built-in templates use the Haxe script shape") {
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);

	Vector<ScriptLanguage::ScriptTemplate> node_templates = language->get_built_in_templates("Node");
	REQUIRE(node_templates.size() == 1);
	const String node_content = node_templates[0].content;
	CHECK(node_content.contains("package;"));
	CHECK(node_content.contains("_IMPORT_"));
	CHECK(node_content.contains("class _CLASS_ extends _BASE_"));
	CHECK(node_content.contains("override public function _ready():Void {"));
	CHECK(node_content.contains("override public function _process(delta:Float):Void {"));

	Vector<ScriptLanguage::ScriptTemplate> object_templates = language->get_built_in_templates("Object");
	REQUIRE(object_templates.size() == 1);
	CHECK_FALSE(object_templates[0].content.contains("_ready"));
	CHECK_FALSE(object_templates[0].content.contains("_process"));

	Ref<Script> script = language->make_template(node_content, "my_player", "Node");
	REQUIRE(script.is_valid());
	const String source = script->get_source_code();
	CHECK(source.contains("import godot.Node;"));
	CHECK(source.contains("class MyPlayer extends Node {"));
	CHECK_FALSE(source.contains("_CLASS_"));
	CHECK_FALSE(source.contains("_BASE_"));
}

TEST_CASE("[Modules][Haxe] a template whose parent is a project class imports that class") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Enemy.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Enemy extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);

	Vector<ScriptLanguage::ScriptTemplate> templates = language->get_built_in_templates("Node");
	REQUIRE(templates.size() == 1);
	Ref<Script> script = language->make_template(templates[0].content, "boss", "Enemy");
	REQUIRE(script.is_valid());
	const String source = script->get_source_code();
	CHECK(source.contains("import game.Enemy;"));
	CHECK(source.contains("class Boss extends Enemy {"));
	CHECK_FALSE(source.contains("import godot.Enemy;"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a templated script gets the package of its path") {
	const String dir = make_scratch_dir();
	SourceDirScope scope(dir);
	HaxeLanguage *language = HaxeLanguage::get_singleton();
	REQUIRE(language != nullptr);

	Ref<Script> script = language->make_template("package;\n\n_IMPORT_\n\nclass _CLASS_ extends _BASE_ {\n}\n", "coin", "Node");
	REQUIRE(script.is_valid());
	CHECK(script->get_source_code().begins_with("package;"));

	const String path = dir.path_join("pickups").path_join("Coin.hx");
	CHECK(HaxeProject::get_package_for_path(path) == "pickups");
	script->set_path(path);
	CHECK(script->get_source_code().begins_with("package pickups;"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] several source directories are class paths") {
	const String dir = make_scratch_dir();
	const String first = dir.path_join("source");
	const String second = dir.path_join("shared");
	const String assets = dir.path_join("assets");
	const String main_path = write_source(first, "Main.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Main extends Node {}\n");
	const String shared_path = write_source(second, "Shared.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Shared extends Node {}\n");
	const String nested_path = write_source(second.path_join("inner"), "Nested.hx",
			"package inner;\n"
			"import godot.Node;\n"
			"class Nested extends Node {}\n");
	const String flat_path = write_source(assets, "Flat.hx", "// flat script data\n");

	{
		SourceDirsScope legacy{ PackedStringArray() };
		SourceDirScope legacy_dir{ dir.path_join("source") };
		const Vector<String> dirs = HaxeProject::get_source_dirs();
		REQUIRE(dirs.size() == 1);
		CHECK(dirs[0] == dir.path_join("source").simplify_path());
	}
	{
		PackedStringArray res_dirs;
		res_dirs.push_back("res://source");
		SourceDirsScope res_scope(res_dirs);
		CHECK(HaxeProject::is_source_file("res://source/Main.hx"));
		CHECK_FALSE(HaxeProject::is_source_file("res://assets/Flat.hx"));
	}

	PackedStringArray configured;
	configured.push_back(first);
	configured.push_back(second);
	configured.push_back(first); // A duplicate entry does not create a second class path.
	SourceDirsScope scope(configured);

	const Vector<String> dirs = HaxeProject::get_source_dirs();
	REQUIRE(dirs.size() == 2);
	CHECK(dirs[0] == first.simplify_path());
	CHECK(dirs[1] == second.simplify_path());
	CHECK(HaxeProject::get_source_dir() == first.simplify_path());

	const Vector<String> sources = HaxeProject::scan_sources();
	CHECK(sources.size() == 3);
	CHECK(sources.has(main_path));
	CHECK(sources.has(shared_path));
	CHECK(sources.has(nested_path));
	CHECK_FALSE(sources.has(flat_path));

	CHECK(HaxeProject::is_source_file(main_path));
	CHECK(HaxeProject::is_source_file(shared_path));
	CHECK_FALSE(HaxeProject::is_source_file(flat_path));
	CHECK_FALSE(HaxeProject::is_source_file(assets));
	CHECK(HaxeProject::get_package_for_path(main_path).is_empty());
	CHECK(HaxeProject::get_package_for_path(nested_path) == "inner");

	Vector<Pair<String, String>> aliases;
	const Vector<String> arguments = HaxeBuild::collect_arguments(false, false, Vector<HaxeBuild::Library>(), Vector<HaxeClassInfo>(), aliases);
	int main_cp = -1;
	int shared_cp = -1;
	for (int i = 0; i + 1 < arguments.size(); i++) {
		if (arguments[i] != "-cp") {
			continue;
		}
		if (arguments[i + 1] == main_path.get_base_dir()) {
			main_cp = i;
		}
		if (arguments[i + 1] == shared_path.get_base_dir()) {
			shared_cp = i;
		}
	}
	CHECK(main_cp >= 0);
	CHECK(shared_cp >= 0);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a disabled source directory is not compiled") {
	const String dir = make_scratch_dir();
	const String enabled_dir = dir.path_join("source");
	const String disabled_dir = dir.path_join("disabled");
	const String enabled_path = write_source(enabled_dir, "On.hx",
			"package;\n"
			"import godot.Node;\n"
			"class On extends Node {}\n");
	const String disabled_path = write_source(disabled_dir, "Off.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Off extends Node {}\n");

	Array configured;
	Dictionary on;
	on["enabled"] = true;
	on["path"] = enabled_dir;
	configured.push_back(on);
	Dictionary off;
	off["enabled"] = false;
	off["path"] = disabled_dir;
	configured.push_back(off);

	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool had_setting = settings->has_setting(HaxeProject::SETTING_SOURCE_DIRS);
	Variant previous;
	if (had_setting) {
		previous = settings->get(HaxeProject::SETTING_SOURCE_DIRS);
	}
	settings->set(HaxeProject::SETTING_SOURCE_DIRS, configured);
	HaxeProject::invalidate();

	const Vector<HaxeProject::SourceDir> entries = HaxeProject::get_source_directories();
	const Vector<String> enabled = HaxeProject::get_source_dirs();
	const Vector<String> sources = HaxeProject::scan_sources();
	const bool enabled_is_source = HaxeProject::is_source_file(enabled_path);
	const bool disabled_is_source = HaxeProject::is_source_file(disabled_path);

	if (had_setting) {
		settings->set(HaxeProject::SETTING_SOURCE_DIRS, previous);
	} else {
		settings->clear(HaxeProject::SETTING_SOURCE_DIRS);
	}
	HaxeProject::invalidate();

	REQUIRE(entries.size() == 2);
	CHECK(entries[0].enabled);
	CHECK(entries[0].path == enabled_dir.simplify_path());
	CHECK_FALSE(entries[1].enabled);
	CHECK(entries[1].path == disabled_dir.simplify_path());
	REQUIRE(enabled.size() == 1);
	CHECK(enabled[0] == enabled_dir.simplify_path());
	CHECK(sources.size() == 1);
	CHECK(sources.has(enabled_path));
	CHECK(enabled_is_source);
	CHECK_FALSE(disabled_is_source);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] static members are never exported properties") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 1.0;\n"
			"\t@:export static var total:Int = 0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(path) == OK);

	List<PropertyInfo> properties;
	script->get_script_property_list(&properties);
	HashSet<String> names;
	for (const PropertyInfo &property : properties) {
		names.insert(property.name);
	}
	CHECK(names.has("speed"));
	CHECK_FALSE(names.has("total"));
	CHECK(script->get_class_info().find_member("total") == nullptr);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an empty dependency list leaves no dependencies key") {
	Vector<HaxeProject::Dependency> dependencies;
	CHECK_FALSE(HaxeProject::serialize_manifest(dependencies).contains("dependencies"));

	HaxeProject::Dependency hxcpp;
	hxcpp.name = "hxcpp";
	hxcpp.version = "4.3.2";
	dependencies.push_back(hxcpp);
	const String text = HaxeProject::serialize_manifest(dependencies);
	CHECK(text.contains("\"dependencies\""));
	CHECK(text.contains("\"hxcpp\""));
	CHECK(text.contains("4.3.2"));
}

TEST_CASE("[Modules][Haxe] haxelib progress is read from the rewritten line") {
	CHECK(HaxeBuild::parse_progress("Downloading haxelib...\n 42%\r") == 42);
	CHECK(HaxeBuild::parse_progress("  7%\r") == 7);
	CHECK(HaxeBuild::parse_progress("100%\r") == 100);
	CHECK(HaxeBuild::parse_progress("  12%\r  63%\r") == 63);
	CHECK(HaxeBuild::parse_progress("Library installed\n") == -1);
	CHECK(HaxeBuild::parse_progress(String()) == -1);
	CHECK(HaxeBuild::parse_progress("Installing hxcpp 4.3.2\n") == -1);
}

TEST_CASE("[Modules][Haxe] export groups become inspector group entries") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:exportGroup(\"Movement\") @:exportSubgroup(\"Ground\") @:export var speed:Float = 1.0;\n"
			"\t@:exportGroup(\"Movement\") @:export var jump:Float = 2.0;\n"
			"\t@:export var armor:Int = 3;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(path) == OK);

	List<PropertyInfo> properties;
	script->get_script_property_list(&properties);

	Vector<String> order;
	String group_name;
	String subgroup_name;
	for (const PropertyInfo &property : properties) {
		if (property.usage & PROPERTY_USAGE_GROUP) {
			group_name = property.name;
			order.push_back("group:" + String(property.name));
		} else if (property.usage & PROPERTY_USAGE_SUBGROUP) {
			subgroup_name = property.name;
			order.push_back("subgroup:" + String(property.name));
		} else {
			order.push_back(String(property.name));
		}
	}
	CHECK(group_name == "Movement");
	CHECK(subgroup_name == "Ground");
	REQUIRE(order.size() == 5);
	CHECK(order[0] == "group:Movement");
	CHECK(order[1] == "subgroup:Ground");
	CHECK(order[2] == "speed");
	CHECK(order[3] == "jump");
	CHECK(order[4] == "armor");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] @:signal registers a signal instead of a method") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node;\n"
			"class Probe extends Node {\n"
			"\t@:signal function died(value:Int):Void {}\n"
			"\tfunction ping():Void {}\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(path) == OK);

	List<MethodInfo> signals;
	script->get_script_signal_list(&signals);
	REQUIRE(signals.size() == 1);
	const MethodInfo &signal = signals.front()->get();
	CHECK(signal.name == StringName("died"));
	REQUIRE(signal.arguments.size() == 1);
	CHECK(signal.arguments[0].name == StringName("value"));
	CHECK(script->has_script_signal("died"));
	CHECK_FALSE(script->has_script_signal("ping"));

	List<MethodInfo> methods;
	script->get_script_method_list(&methods);
	bool signal_listed_as_method = false;
	for (const MethodInfo &method : methods) {
		if (method.name == StringName("died")) {
			signal_listed_as_method = true;
		}
	}
	CHECK_FALSE(signal_listed_as_method);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an export hint exports the property on its own") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:exportRange(0, 500, 1) var health:Float = 100.0;\n"
			"\t@:exportEnum(\"Idle,Run\") var state:String = \"Idle\";\n"
			"\t@:exportEnum(\"On\", \"Off\") var mode:Int = 0;\n"
			"\t@:exportFile(\"*.png\") var icon:String = \"\";\n"
			"\t@:exportDir var folder:String = \"\";\n"
			"\t@:exportMultiline var notes:String = \"\";\n"
			"\t@:exportGroup(\"Only a heading\") var plain:Int = 0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(path) == OK);

	List<PropertyInfo> properties;
	script->get_script_property_list(&properties);
	HashMap<String, PropertyInfo> by_name;
	for (const PropertyInfo &property : properties) {
		by_name[property.name] = property;
	}

	REQUIRE(by_name.has("health"));
	CHECK(by_name["health"].hint == PROPERTY_HINT_RANGE);
	CHECK(by_name["health"].hint_string == "0,500,1");

	REQUIRE(by_name.has("state"));
	CHECK(by_name["state"].hint == PROPERTY_HINT_ENUM);
	CHECK(by_name["state"].hint_string == "Idle,Run");

	REQUIRE(by_name.has("mode"));
	CHECK(by_name["mode"].hint == PROPERTY_HINT_ENUM);
	CHECK(by_name["mode"].hint_string == "On,Off");

	REQUIRE(by_name.has("icon"));
	CHECK(by_name["icon"].hint == PROPERTY_HINT_FILE);
	CHECK(by_name["icon"].hint_string == "*.png");

	REQUIRE(by_name.has("folder"));
	CHECK(by_name["folder"].hint == PROPERTY_HINT_DIR);

	REQUIRE(by_name.has("notes"));
	CHECK(by_name["notes"].hint == PROPERTY_HINT_MULTILINE_TEXT);

	CHECK_FALSE(by_name.has("plain"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the library list shows installed libraries haxe.json omits") {
	const String dir = make_scratch_dir();
	const String hxcpp_root = dir.path_join("hxcpp").path_join("4.3.2");
	(void)write_source(hxcpp_root, "haxelib.json", "{\"name\": \"hxcpp\", \"version\": \"4.3.2\"}\n");
	(void)write_source(dir.path_join("hxcpp"), ".current", "4.3.2\n");
	const String addons_root = dir.path_join("addons");
	(void)write_source(addons_root, "haxelib.json", "{\"name\": \"addons\", \"classPath\": \"src\"}\n");
	DirAccess::make_dir_recursive_absolute(addons_root.path_join("src"));
	DirAccess::make_dir_recursive_absolute(dir.path_join("notalib"));

	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool had_setting = settings->has_setting(HaxeProject::SETTING_HAXELIB_DIR);
	Variant previous;
	if (had_setting) {
		previous = settings->get(HaxeProject::SETTING_HAXELIB_DIR);
	}
	settings->set(HaxeProject::SETTING_HAXELIB_DIR, dir);

	Vector<HaxeBuild::Library> libraries;
	HaxeBuild::list_installed_libraries(libraries);

	if (had_setting) {
		settings->set(HaxeProject::SETTING_HAXELIB_DIR, previous);
	} else {
		settings->clear(HaxeProject::SETTING_HAXELIB_DIR);
	}

	REQUIRE(libraries.size() == 2);
	CHECK(libraries[0].name == "addons");
	CHECK(libraries[0].version == "dev");
	CHECK(libraries[0].path == addons_root);
	CHECK(libraries[0].class_path == addons_root.path_join("src"));
	CHECK_FALSE(libraries[0].declared);
	CHECK(libraries[1].name == "hxcpp");
	CHECK(libraries[1].version == "4.3.2");
	CHECK(libraries[1].path == hxcpp_root);
	CHECK_FALSE(libraries[1].declared);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a library with a comma encoded name and version resolves") {
	const String dir = make_scratch_dir();
	const String library_root = dir.path_join("thx,core");
	const String version_root = library_root.path_join("0,44,0");
	(void)write_source(version_root, "haxelib.json", "{\"name\": \"thx.core\", \"classPath\": \"src\"}\n");
	(void)write_source(library_root, ".current", "0.44.0\n");

	HaxelibDirScope scope(dir);

	Vector<HaxeBuild::Library> libraries;
	HaxeBuild::list_installed_libraries(libraries);
	REQUIRE(libraries.size() == 1);
	CHECK(libraries[0].name == "thx.core");
	CHECK(libraries[0].version == "0.44.0");
	CHECK(libraries[0].path == version_root);

	Vector<String> versions;
	HaxeBuild::list_library_versions("thx.core", versions);
	REQUIRE(versions.size() == 1);
	CHECK(versions[0] == "0.44.0");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a library with a dotted version directory still resolves") {
	const String dir = make_scratch_dir();
	const String version_root = dir.path_join("mylib").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json", "{\"name\": \"mylib\"}\n");

	HaxelibDirScope scope(dir);

	Vector<HaxeBuild::Library> libraries;
	HaxeBuild::list_installed_libraries(libraries);
	REQUIRE(libraries.size() == 1);
	CHECK(libraries[0].name == "mylib");
	CHECK(libraries[0].version == "1.0.0");
	CHECK(libraries[0].path == version_root);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the version list is dotted, newest first, and names dev") {
	const String dir = make_scratch_dir();
	const String multi = dir.path_join("multi");
	(void)write_source(multi.path_join("1,0,0"), "haxelib.json", "{\"name\": \"multi\"}\n");
	(void)write_source(multi.path_join("2,3,1"), "haxelib.json", "{\"name\": \"multi\"}\n");
	(void)write_source(dir.path_join("dotted").path_join("0.9.0"), "haxelib.json", "{\"name\": \"dotted\"}\n");
	(void)write_source(dir.path_join("hand"), "haxelib.json", "{\"name\": \"hand\"}\n");

	HaxelibDirScope scope(dir);

	Vector<String> versions;
	HaxeBuild::list_library_versions("multi", versions);
	REQUIRE(versions.size() == 2);
	CHECK(versions[0] == "2.3.1");
	CHECK(versions[1] == "1.0.0");

	HaxeBuild::list_library_versions("dotted", versions);
	REQUIRE(versions.size() == 1);
	CHECK(versions[0] == "0.9.0");

	HaxeBuild::list_library_versions("hand", versions);
	REQUIRE(versions.size() == 1);
	CHECK(versions[0] == "dev");

	HaxeBuild::list_library_versions("missing", versions);
	CHECK(versions.is_empty());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] released versions are parsed from haxelib info") {
	const String output =
			"Name: thx.core\n"
			"Tags: cross, utility\n"
			"Releases:\n"
			"  2014-08-24 04:29:15 0.5.0 : first formal release\n"
			"  2019-11-02 21:03:00 0.44.0 : latest\n"
			"Description:\n"
			"  A collection of utility classes.\n";
	const Vector<String> versions = HaxeBuild::parse_available_versions(output);
	REQUIRE(versions.size() == 2);
	CHECK(versions[0] == "0.5.0");
	CHECK(versions[1] == "0.44.0");

	CHECK(HaxeBuild::parse_available_versions("Name: x\n").is_empty());
	CHECK(HaxeBuild::parse_available_versions("").is_empty());
}

TEST_CASE("[Modules][Haxe] export custom features become Haxe defines for a game build") {
	Vector<String> features;
	features.push_back("MOBILE_BUTTONS");
	features.push_back("my_feature");
	HaxeBuild::set_runtime_features(features);

	if (!HaxeSupport::is_available()) {
		HaxeBuild::set_runtime_features(Vector<String>());
		return;
	}

	const String dir = make_scratch_dir();
	(void)write_source(dir, "Main.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Main extends Node {\n"
			"}\n");
	SourceDirScope scope(dir);

	const auto has_define = [](const Vector<String> &p_arguments, const String &p_define) {
		for (int i = 0; i + 1 < p_arguments.size(); i++) {
			if (p_arguments[i] == "-D" && p_arguments[i + 1] == p_define) {
				return true;
			}
		}
		return false;
	};

	Vector<HaxeBuild::Library> libraries;
	Vector<HaxeClassInfo> classes;
	Vector<Pair<String, String>> mappings;
	const Vector<String> game = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings);
	CHECK(has_define(game, "MOBILE_BUTTONS"));
	CHECK(has_define(game, "my_feature"));

	Vector<HaxeClassInfo> editor_classes;
	Vector<Pair<String, String>> editor_mappings;
	const Vector<String> editor = HaxeBuild::collect_arguments(true, true, libraries, editor_classes, editor_mappings);
	CHECK_FALSE(has_define(editor, "MOBILE_BUTTONS"));
	CHECK_FALSE(has_define(editor, "my_feature"));

	OS::get_singleton()->set_environment("GODOT_EDITOR_CUSTOM_FEATURES", "MOBILE_BUTTONS, editor_run");
	Vector<HaxeClassInfo> run_classes;
	Vector<Pair<String, String>> run_mappings;
	const Vector<String> run = HaxeBuild::collect_arguments(true, false, libraries, run_classes, run_mappings);
	CHECK(has_define(run, "MOBILE_BUTTONS"));
	CHECK(has_define(run, "editor_run"));

	const Vector<String> run_editor = HaxeBuild::collect_arguments(true, true, libraries, run_classes, run_mappings);
	CHECK_FALSE(has_define(run_editor, "editor_run"));

	OS::get_singleton()->unset_environment("GODOT_EDITOR_CUSTOM_FEATURES");
	const Vector<String> run_after = HaxeBuild::collect_arguments(true, false, libraries, run_classes, run_mappings);
	CHECK_FALSE(has_define(run_after, "editor_run"));

	HaxeBuild::set_runtime_features(Vector<String>());
	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an export preset's compiler options join the build arguments") {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	REQUIRE(settings != nullptr);
	const Variant previous_dce = settings->get(HaxeProject::SETTING_DCE);

	settings->set(HaxeProject::SETTING_DCE, "std");
	CHECK(HaxeProject::get_dce() == "std");

	const Vector<String> baseline_tokens = HaxeBuild::options_arguments(HaxeBuild::Options());
	REQUIRE(baseline_tokens.size() == 2);
	CHECK(baseline_tokens[0] == "-dce");
	CHECK(baseline_tokens[1] == "std");

	HaxeBuild::Options overrides;
	overrides.dce = "no";
	overrides.defines.push_back("RELEASE");
	overrides.defines.push_back("FEATURE=1");
	overrides.arguments.push_back("--no-opt");

	const Vector<String> tokens = HaxeBuild::options_arguments(overrides);
	REQUIRE(tokens.size() == 7);
	CHECK(tokens[0] == "-dce");
	CHECK(tokens[1] == "no");
	CHECK(tokens[2] == "-D");
	CHECK(tokens[3] == "RELEASE");
	CHECK(tokens[4] == "-D");
	CHECK(tokens[5] == "FEATURE=1");
	CHECK(tokens[6] == "--no-opt");

	HaxeBuild::Options bogus;
	bogus.dce = "sometimes";
	CHECK(bogus.resolved().dce == "std");
	HaxeBuild::Options padded;
	padded.defines.push_back("  A  ");
	padded.defines.push_back("   ");
	REQUIRE(padded.resolved().defines.size() == 1);
	CHECK(padded.resolved().defines[0] == "A");

	CHECK(HaxeBuild::Options().is_default());
	HaxeBuild::Options same_mode;
	same_mode.dce = "std";
	CHECK(same_mode.is_default());
	CHECK_FALSE(overrides.is_default());

	if (HaxeSupport::is_available()) {
		const String dir = make_scratch_dir();
		(void)write_source(dir, "Main.hx",
				"package;\n"
				"import godot.Node;\n"
				"class Main extends Node {\n"
				"}\n");
		SourceDirScope scope(dir);

		Vector<HaxeBuild::Library> libraries;
		Vector<HaxeClassInfo> classes;
		Vector<Pair<String, String>> mappings;
		const Vector<String> arguments = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings, String(), String(), overrides);
		REQUIRE(arguments.size() >= tokens.size());
		const int start = arguments.size() - tokens.size();
		for (int i = 0; i < tokens.size(); i++) {
			CHECK_MESSAGE(arguments[start + i] == tokens[i], vformat("token %d of the preset options", i));
		}
		remove_scratch_dir(dir);
	}

	const String stamp_default = HaxeBuild::current_stamp(false, false);
	const String stamp_override = HaxeBuild::current_stamp(false, false, String(), overrides);
	CHECK(stamp_default != stamp_override);
	CHECK(stamp_override == HaxeBuild::current_stamp(false, false, String(), overrides));

	settings->set(HaxeProject::SETTING_DCE, previous_dce);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Editor][Modules][Haxe] the export preset exposes the Haxe compiler options") {
	Ref<HaxeExportPlugin> plugin;
	plugin.instantiate();
	const String dir = make_scratch_dir();
	const String libs = make_scratch_dir();

	{
		SourceDirScope sources(dir);
		HaxelibDirScope libraries(libs);
		List<EditorExportPlatform::ExportOption> options;
		plugin->_get_export_options(Ref<EditorExportPlatform>(), &options);
		CHECK(options.is_empty());
	}

	(void)write_source(dir, "Main.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Main extends Node {\n"
			"}\n");
	{
		SourceDirScope sources(dir);
		HaxelibDirScope libraries(libs);
		List<EditorExportPlatform::ExportOption> options;
		plugin->_get_export_options(Ref<EditorExportPlatform>(), &options);

		bool has_dce = false;
		bool has_defines = false;
		bool has_arguments = false;
		for (const EditorExportPlatform::ExportOption &option : options) {
			const StringName name = option.option.name;
			if (name == "haxe/dce") {
				has_dce = true;
				CHECK(option.option.type == Variant::INT);
				CHECK((int)option.default_value == 0);
			} else if (name == "haxe/defines") {
				has_defines = true;
				CHECK(option.option.type == Variant::PACKED_STRING_ARRAY);
				CHECK(PackedStringArray(option.default_value).is_empty());
			} else if (name == "haxe/extra_arguments") {
				has_arguments = true;
				CHECK(option.option.type == Variant::PACKED_STRING_ARRAY);
				CHECK(PackedStringArray(option.default_value).is_empty());
			}
		}
		CHECK(has_dce);
		CHECK(has_defines);
		CHECK(has_arguments);
	}

	remove_scratch_dir(dir);
	remove_scratch_dir(libs);
}
#endif

TEST_CASE("[Modules][Haxe] build errors are formatted with the file and position") {
	HaxeBuild::Result result;
	ScriptLanguage::ScriptError located;
	located.path = "res://source/Main.hx";
	located.line = 12;
	located.column = 4;
	located.message = "Unknown identifier : foo\n";
	result.errors.push_back(located);
	ScriptLanguage::ScriptError unlocated;
	unlocated.message = "hxcpp failed to link";
	result.errors.push_back(unlocated);

	CHECK(HaxeBuild::format_errors(result) ==
			"res://source/Main.hx:12:4: Unknown identifier : foo\nhxcpp failed to link");
	CHECK(HaxeBuild::format_errors(HaxeBuild::Result()).is_empty());
}

TEST_CASE("[Modules][Haxe] a project path with spaces is aliased for hxcpp") {
	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = make_scratch_dir();
	const String spaced = dir.path_join("my game");
	(void)write_source(spaced, "Main.hx",
			"package;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n");
	SourceDirScope scope(spaced);

	Vector<HaxeBuild::Library> libraries;
	Vector<HaxeClassInfo> classes;
	Vector<Pair<String, String>> mappings;
	const Vector<String> arguments = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings);

	String aliased_source;
	for (const Pair<String, String> &mapping : mappings) {
		CHECK_FALSE(mapping.first.contains(" "));
		if (mapping.second == spaced) {
			aliased_source = mapping.first;
		}
	}
	REQUIRE_FALSE(aliased_source.is_empty());
	REQUIRE(arguments.size() >= 2);
	CHECK(arguments[0] == "-cp");
	CHECK(arguments[1] == aliased_source);

	const String state = HaxeProject::get_space_free_state_dir("haxe_class_path");
	CHECK_FALSE(state.is_empty());
	CHECK_FALSE(state.contains(" "));
	if (!state.is_empty()) {
		(void)HaxeProject::remove_directory(state.path_join(HaxeProject::get_project_root().md5_text().substr(0, 12)));
	}

	const Vector<String> ios_arguments = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings, HaxeProject::IOS_TARGET);
	CHECK(ios_arguments.has("ios"));
	CHECK(ios_arguments.has("HXCPP_ARM64"));
	CHECK_FALSE(ios_arguments.has("dll_link"));
	CHECK_FALSE(ios_arguments.has("dll_export"));
	const Vector<String> host_arguments = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings);
	CHECK(host_arguments.has("dll_link"));
	CHECK(host_arguments.has("dll_export"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] cache cleanup removes a nested directory tree") {
	const String dir = make_scratch_dir();
	const String tree = dir.path_join("cache").path_join("a").path_join("b");
	(void)write_source(tree, "notes.txt", "content\n");
	CHECK(HaxeProject::remove_directory(dir.path_join("cache")) == OK);
	CHECK_FALSE(DirAccess::dir_exists_absolute(dir.path_join("cache")));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] cache cleanup removes a symbolic link without following it") {
	const String dir = make_scratch_dir();
	const String target = dir.path_join("source");
	(void)write_source(target, "Main.hx", "class Main {}\n");
	const String cache = dir.path_join("cache");
	DirAccess::make_dir_recursive_absolute(cache);
	Ref<DirAccess> links = DirAccess::open(cache);
	REQUIRE(links.is_valid());
	if (links->create_link(target, "cp0") != OK) {
		remove_scratch_dir(dir);
		return;
	}
	CHECK(links->is_link("cp0"));

	CHECK(HaxeProject::remove_directory(cache) == OK);
	CHECK_FALSE(DirAccess::dir_exists_absolute(cache));
	CHECK(FileAccess::exists(target.path_join("Main.hx")));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the toolchain glue includes hxcpp before its own header") {
	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = HaxeSupport::get_dir();
	REQUIRE_FALSE(dir.is_empty());
	Ref<FileAccess> file = FileAccess::open(dir.path_join("toolchain").path_join("glue.cpp"), FileAccess::READ);
	REQUIRE(file.is_valid());
	const String source = file->get_as_utf8_string();

	const int hxcpp = source.find("#include <hxcpp.h>");
	const int glue_header = source.find("#include \"hxgodot_glue.h\"");
	REQUIRE(hxcpp >= 0);
	REQUIRE(glue_header >= 0);
	CHECK_MESSAGE(hxcpp < glue_header, "glue.cpp must include <hxcpp.h> before hxgodot_glue.h");
}

TEST_CASE("[Modules][Haxe] the glue clears the value binding only on a value type") {
	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = HaxeSupport::get_dir();
	REQUIRE_FALSE(dir.is_empty());
	Ref<FileAccess> file = FileAccess::open(dir.path_join("toolchain").path_join("glue.cpp"), FileAccess::READ);
	REQUIRE(file.is_valid());
	const String source = file->get_as_utf8_string();

	CHECK(source.find("bool class_has_value_binding(hx::Class p_class)") >= 0);
	CHECK(source.find("if (class_has_value_binding(cls)) {") >= 0);
	CHECK(source.find("g_value_binding_cache") >= 0);
	CHECK(source.find("value.mPtr->__SetField(String(\"__hxowner\"), null(), HX_PROP_DYNAMIC);") >= 0);
}

TEST_CASE("[Modules][Haxe] a packed byte array crosses the wire one byte per element") {
	PackedByteArray array;
	array.resize(4);
	array.set(0, 0x00);
	array.set(1, 0x20);
	array.set(2, 0xFF);
	array.set(3, 0x41);

	Vector<uint8_t> blob;
	hx_value_encode_variant(array, blob);

	REQUIRE(blob.size() == 1 + 4 + 4);
	CHECK(blob[0] == HXG_PACKED_BYTE_ARRAY);
	CHECK(blob[1] == 4);
	CHECK(blob[2] == 0);
	CHECK(blob[3] == 0);
	CHECK(blob[4] == 0);
	CHECK(blob[5] == 0x00);
	CHECK(blob[6] == 0x20);
	CHECK(blob[7] == 0xFF);
	CHECK(blob[8] == 0x41);

	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = HaxeSupport::get_dir();
	Ref<FileAccess> file = FileAccess::open(dir.path_join("toolchain").path_join("glue.cpp"), FileAccess::READ);
	REQUIRE(file.is_valid());
	const String source = file->get_as_utf8_string();

	const int decoder = source.find("Dynamic decode_container(Reader &p_reader, int p_kind) {");
	REQUIRE(decoder >= 0);
	const int byte_case = source.find("case HXG_PACKED_BYTE_ARRAY: {", decoder);
	REQUIRE(byte_case >= 0);
	const int int_case = source.find("case HXG_PACKED_INT32_ARRAY:", byte_case);
	REQUIRE(int_case > byte_case);
	const String byte_block = source.substr(byte_case, int_case - byte_case);
	CHECK(byte_block.find("read_u8(value)") >= 0);
	CHECK_MESSAGE(byte_block.find("read_u64(value)") < 0, "a byte array must read one byte per element");
}

TEST_CASE("[Modules][Haxe] a script constructor binds its node before the body runs") {
	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = HaxeSupport::get_dir();
	REQUIRE_FALSE(dir.is_empty());

	Ref<FileAccess> object_file = FileAccess::open(dir.path_join("std").path_join("hxgodot").path_join("NativeObject.hx"), FileAccess::READ);
	REQUIRE(object_file.is_valid());
	const String object_source = object_file->get_as_utf8_string();
	const int self_lookup = object_source.find("Native.scriptSelfId(this)");
	const int create_call = object_source.find("Native.newObject(__engineClass)");
	REQUIRE(self_lookup >= 0);
	REQUIRE(create_call >= 0);
	CHECK_MESSAGE(self_lookup < create_call, "the wrapper must ask for the script object before creating a new one");
	CHECK(object_source.find("__hxgodotId = selfId") >= 0);
	CHECK(object_source.find("Native.bindWrapper(this, selfId)") < 0);

	Ref<FileAccess> native_file = FileAccess::open(dir.path_join("std").path_join("hxgodot").path_join("Native.hx"), FileAccess::READ);
	REQUIRE(native_file.is_valid());
	const String native_source = native_file->get_as_utf8_string();
	CHECK(native_source.find("\"hxgodot_haxe_script_self_id\"") >= 0);

	Ref<FileAccess> header_file = FileAccess::open(dir.path_join("toolchain").path_join("hxgodot_glue.h"), FileAccess::READ);
	REQUIRE(header_file.is_valid());
	CHECK(header_file->get_as_utf8_string().find("String hxgodot_haxe_script_self_id(Dynamic p_wrapper);") >= 0);

	Ref<FileAccess> glue_file = FileAccess::open(dir.path_join("toolchain").path_join("glue.cpp"), FileAccess::READ);
	REQUIRE(glue_file.is_valid());
	const String glue_source = glue_file->get_as_utf8_string();
	CHECK(glue_source.find("String hxgodot_haxe_script_self_id(Dynamic p_wrapper)") >= 0);
	CHECK(glue_source.find("__GetClass().mPtr != t_script_class") >= 0);
	CHECK(glue_source.find("t_script_object_id = previous_id;") >= 0);
	CHECK(glue_source.find("t_script_class = previous_class;") >= 0);
}

TEST_CASE("[Modules][Haxe] the web toolchain finds emcc through the setting, EMSDK or PATH") {
	const String dir = make_scratch_dir();
	const String emsdk = dir.path_join("emsdk");
	const String emscripten = emsdk.path_join("upstream/emscripten");
	DirAccess::make_dir_recursive_absolute(emscripten);
	(void)write_source(emscripten, "emcc", "");
	(void)write_source(emsdk, "emsdk_env.sh", "");

	String emcc;
	String error;

	CHECK(HaxeBuild::resolve_web_emcc(emscripten.path_join("emcc"), String(), String(), emcc, error));
	CHECK(emcc == emscripten.path_join("emcc"));
	CHECK(error.is_empty());

	CHECK(HaxeBuild::resolve_web_emcc(emsdk, String(), String(), emcc, error));
	CHECK(emcc == emscripten.path_join("emcc"));
	CHECK(HaxeBuild::resolve_web_emcc(emscripten, String(), String(), emcc, error));
	CHECK(emcc == emscripten.path_join("emcc"));

	CHECK_FALSE(HaxeBuild::resolve_web_emcc(dir.path_join("missing"), emsdk, emscripten, emcc, error));
	CHECK(emcc.is_empty());
	CHECK(error.contains("haxe/web/emcc_path"));
	CHECK(error.contains("upstream/emscripten"));

	CHECK(HaxeBuild::resolve_web_emcc(String(), emsdk, "/nowhere", emcc, error));
	CHECK(emcc == emscripten.path_join("emcc"));

	const String bin = dir.path_join("bin");
	DirAccess::make_dir_recursive_absolute(bin);
	(void)write_source(bin, "emcc", "");
	CHECK(HaxeBuild::resolve_web_emcc(String(), "", bin + HaxeBuild::path_list_separator() + "/usr/bin:/bin", emcc, error));
	CHECK(emcc == bin.path_join("emcc"));

	CHECK_FALSE(HaxeBuild::resolve_web_emcc(String(), String(), dir.path_join("empty"), emcc, error));
	CHECK(emcc.is_empty());
	CHECK(error.contains("haxe/web/emcc_path"));
	CHECK(error.contains("EMSDK"));
	CHECK(error.contains("4.0.11"));

	Vector<Pair<String, String>> environment = HaxeBuild::web_toolchain_environment(emscripten.path_join("emcc"));
	REQUIRE(environment.size() == 2);
	CHECK(environment[0].first == "PATH");
	CHECK(environment[0].second.contains(emscripten));
	CHECK(environment[1].first == "EMSDK");
	CHECK(environment[1].second == emsdk);

	environment = HaxeBuild::web_toolchain_environment(bin.path_join("emcc"));
	REQUIRE(environment.size() == 1);
	CHECK(environment[0].first == "PATH");
	CHECK(environment[0].second.contains(bin));

	remove_scratch_dir(dir);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][Haxe] the web toolchain identity names the compiler file") {
	const String dir = make_scratch_dir();
	const String emcc = write_source(dir, "emcc", "");
	const String other = write_source(dir.path_join("other"), "emcc", "");
	REQUIRE_FALSE(emcc.is_empty());

	CHECK(HaxeBuild::web_toolchain_identity(emcc) == HaxeBuild::web_toolchain_identity(emcc));
	CHECK(HaxeBuild::web_toolchain_identity(emcc) != HaxeBuild::web_toolchain_identity(other));
	CHECK(HaxeBuild::web_toolchain_identity(emcc).begins_with(emcc + ":"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Editor][Modules][Haxe] the web toolchain path is an editable editor setting") {
	EditorSettings *settings = EditorSettings::get_singleton();
	REQUIRE(settings != nullptr);

	HaxeBuild::register_web_editor_settings();
	REQUIRE(settings->has_setting(HaxeBuild::SETTING_WEB_EMCC));

	const Variant previous = settings->get_setting(HaxeBuild::SETTING_WEB_EMCC);
	settings->set_setting(HaxeBuild::SETTING_WEB_EMCC, "sentinel-emcc");
	CHECK(String(settings->get_setting(HaxeBuild::SETTING_WEB_EMCC)) == "sentinel-emcc");
	settings->set_setting(HaxeBuild::SETTING_WEB_EMCC, previous);

	bool has_file_hint = false;
	List<PropertyInfo> properties;
	settings->get_property_list(&properties);
	for (const PropertyInfo &property : properties) {
		if (property.name == HaxeBuild::SETTING_WEB_EMCC) {
			has_file_hint = property.hint == PROPERTY_HINT_GLOBAL_FILE;
		}
	}
	CHECK(has_file_hint);
}
#endif

TEST_CASE("[Modules][Haxe] an implicit `this` receiver falls back to the edited class") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);
	const String mark = String::chr(0xFFFF);

	const HashSet<String> position = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tposition." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(position.has("x"));
	CHECK(position.has("y"));

	const HashSet<String> own = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tvar target:godot.Node = null;\n"
			"\tfunction f() {\n"
			"\t\ttarget." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(own.has("add_child"));
	CHECK(own.has("get_parent"));

	const HashSet<String> parent = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\toverride public function _ready():Void {\n"
			"\t\tsuper." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(parent.has("_ready"));
	CHECK(parent.has("_process"));
	CHECK(parent.has("add_child"));
	CHECK(parent.has("get_parent"));

	const HashSet<String> self = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tself." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(self.has("position"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the Haxe standard library completes like any other type") {
	HaxeStdLibrary *stdlib = HaxeStdLibrary::get_singleton();
	if (!stdlib->ensure_indexed()) {
		return;
	}
	const String mark = String::chr(0xFFFF);

	const HashSet<String> scope = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tStringTo" +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(scope.has("StringTools"));

	const HashSet<String> array_scope = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tArra" +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(array_scope.has("Array"));

	const HashSet<String> members = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tvar list:Array<Int> = null;\n"
			"\t\tlist." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(members.has("push"));
	CHECK(members.has("length"));
	CHECK(members.has("join"));
	CHECK(members.has("concat"));
	CHECK_FALSE(members.has("add_child"));

	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("StringTools", "StringTools", String(), nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS);
	CHECK(result.script_path.begins_with(stdlib->get_std_dir()));
}

TEST_CASE("[Modules][Haxe] imported standard library types complete by their short name") {
	HaxeStdLibrary *stdlib = HaxeStdLibrary::get_singleton();
	if (!stdlib->ensure_indexed()) {
		return;
	}
	const String mark = String::chr(0xFFFF);

	const HashSet<String> scope = completion_names(
			"import haxe.io.Path;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tPat" +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(scope.has("Path"));

	const HashSet<String> static_members = completion_names(
			"import haxe.io.Path;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tPath." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(static_members.has("directory"));
	CHECK(static_members.has("join"));
	CHECK(static_members.has("normalize"));

	const HashSet<String> instance_members = completion_names(
			"import haxe.io.Path;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tvar p = new Path(\"a/b.txt\");\n"
			"\t\tp." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(instance_members.has("file"));
	CHECK(instance_members.has("dir"));
	CHECK(instance_members.has("ext"));
	CHECK(instance_members.has("toString"));
}

TEST_CASE("[Modules][Haxe] a file whose primary type is an enum is indexed") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Color.hx",
			"package game;\n"
			"enum Color {\n"
			"\tRed;\n"
			"\tRgb(r:Int, g:Int, b:Int);\n"
			"}\n");
	SourceDirScope scope(dir);

	const HashSet<String> constructors = completion_names(
			"package game;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tColor." +
			String::chr(0xFFFF) + "\n"
								  "\t}\n"
								  "}\n");
	CHECK(constructors.has("Red"));
	CHECK(constructors.has("Rgb"));

	const HashSet<String> imports = completion_names("import game.Co" + String::chr(0xFFFF) + "\n");
	CHECK(imports.has("Color"));

	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("Color", "Color", path, nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS);
	CHECK(result.script_path == path);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an omitted `:Type` is inferred from the initializer") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Probe.hx",
			"package game;\n"
			"import godot.Node;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed = 120.0;\n"
			"\t@:export var label = \"name\";\n"
			"\t@:export var count = 3;\n"
			"\t@:export var names = [];\n"
			"\t@:export var properties = {};\n"
			"\tvar target = new Node();\n"
			"\tfinal limit = 4;\n"
			"}\n");

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(path, info));

	const HaxeMemberInfo *speed = info.find_member("speed");
	REQUIRE(speed != nullptr);
	CHECK(speed->type == "Float");
	CHECK(speed->to_property_info().type == Variant::FLOAT);

	const HaxeMemberInfo *label = info.find_member("label");
	REQUIRE(label != nullptr);
	CHECK(label->type == "String");
	CHECK(label->to_property_info().type == Variant::STRING);

	const HaxeMemberInfo *count = info.find_member("count");
	REQUIRE(count != nullptr);
	CHECK(count->type == "Int");

	const HaxeMemberInfo *names = info.find_member("names");
	REQUIRE(names != nullptr);
	CHECK(names->type == "Array<Dynamic>");

	const HaxeMemberInfo *properties = info.find_member("properties");
	REQUIRE(properties != nullptr);
	CHECK(properties->type == "Dictionary");

	const HaxeMemberInfo *target = info.find_variable("target");
	REQUIRE(target != nullptr);
	CHECK(target->type == "Node");
	const HaxeMemberInfo *limit = info.find_variable("limit");
	REQUIRE(limit != nullptr);
	CHECK(limit->type == "Int");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a local without `:Type` completes through its initializer") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);
	const String mark = String::chr(0xFFFF);

	const HashSet<String> names = completion_names(
			"package game;\n"
			"import godot.Node;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tvar n = new Node();\n"
			"\t\tn." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(names.has("add_child"));
	CHECK(names.has("get_parent"));
	CHECK(names.has("queue_free"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a call-result receiver completes the returned type") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);
	const String mark = String::chr(0xFFFF);

	const HashSet<String> parent = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tget_parent()." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(parent.has("add_child"));
	CHECK(parent.has("call_deferred"));
	CHECK(parent.has("get_children"));
	CHECK(parent.has("queue_free"));

	const HashSet<String> chained = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tget_parent().get_parent()." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(chained.has("add_child"));

	const HashSet<String> vector = completion_names(
			"import godot.Vector2;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tVector2(1, 2)." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(vector.has("x"));
	CHECK(vector.has("y"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a typed accessor and `cast` refine the receiver type") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir.path_join("game"), "Main.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"}\n");
	SourceDirScope scope(dir);
	const String mark = String::chr(0xFFFF);

	const HashSet<String> typed = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"import godot.Sprite2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tget_node(\"Hero\", Sprite2D)." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(typed.has("texture"));
	CHECK(typed.has("centered"));
	CHECK(typed.has("frame"));

	const HashSet<String> casted = completion_names(
			"package game;\n"
			"import godot.Node2D;\n"
			"import godot.Sprite2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tcast(get_node(\"Hero\"), Sprite2D)." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			path);
	CHECK(casted.has("texture"));
	CHECK(casted.has("centered"));
	CHECK(casted.has("frame"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] completion resolves a class from an installed library") {
	const String dir = make_scratch_dir();
	const String haxelib_root = dir.path_join("haxelib");
	const String version_root = haxelib_root.path_join("mylib").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json",
			"{\n"
			"\t\"name\": \"mylib\",\n"
			"\t\"classPath\": \"src\"\n"
			"}\n");
	const String widget_path = write_source(version_root.path_join("src").path_join("mylib"), "Widget.hx",
			"package mylib;\n"
			"class Widget {\n"
			"\tpublic var label:String;\n"
			"\tpublic var count:Int;\n"
			"\tpublic static function create():Widget {\n"
			"\t\treturn new Widget();\n"
			"\t}\n"
			"\tpublic function resize(width:Int):Void {}\n"
			"}\n");

	HaxelibDirScope scope(haxelib_root);
	const String mark = String::chr(0xFFFF);

	HaxeLibraryIndex *libraries = HaxeLibraryIndex::get_singleton();
	REQUIRE(libraries->ensure_indexed());
	CHECK(libraries->has_type("mylib.Widget"));
	CHECK(libraries->has_type("Widget"));
	HaxeClassInfo info;
	REQUIRE(libraries->get_type_info("mylib.Widget", info));
	CHECK(info.find_variable("label") != nullptr);
	CHECK(info.find_function("resize") != nullptr);

	const HashSet<String> roots = completion_names("import " + mark + "\n");
	CHECK(roots.has("mylib"));
	const HashSet<String> package = completion_names("import mylib." + mark + "\n");
	CHECK(package.has("Widget"));

	const HashSet<String> types = completion_names(
			"class Main {\n"
			"\tvar w:" +
			mark + "\n"
				   "}\n");
	CHECK(types.has("mylib.Widget"));

	const HashSet<String> members = completion_names(
			"import mylib.Widget;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tvar w:Widget;\n"
			"\t\tw." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(members.has("label"));
	CHECK(members.has("count"));
	CHECK(members.has("resize"));
	CHECK_FALSE(members.has("create"));

	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("Widget.", "label", String(), nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS_PROPERTY);
	CHECK(result.script_path == widget_path);

	remove_scratch_dir(dir);
	libraries->invalidate();
	CHECK_FALSE(libraries->ensure_indexed());
	CHECK_FALSE(libraries->has_type("mylib.Widget"));
}

TEST_CASE("[Modules][Haxe] the packaged library path shares the build name") {
#if defined(WINDOWS_ENABLED)
	const String extension = "dll";
#elif defined(MACOS_ENABLED)
	const String extension = "dylib";
#else
	const String extension = "dso";
#endif

	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool had_name = settings->has_setting("application/config/name");
	const Variant previous = had_name ? settings->get_setting("application/config/name") : Variant();

	settings->set_setting("application/config/name", "New Game Project");
	const String built = HaxeProject::get_output_library_path(true, false).get_file();
	CHECK(built == "New_Game_Project." + extension);
	CHECK(HaxeProject::get_packaged_library_path() == "res://haxe/" + built);

	settings->set_setting("application/config/name", "9lives.game");
	CHECK(HaxeProject::get_packaged_library_path() == "res://haxe/G9lives_game." + extension);

	if (had_name) {
		settings->set_setting("application/config/name", previous);
	} else {
		settings->clear("application/config/name");
	}
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Editor][Modules][Haxe] conditional compilation lines use the comment colour") {
	Ref<HaxeSyntaxHighlighter> highlighter;
	highlighter.instantiate();
	TextEdit *text_edit = memnew(TextEdit);
	text_edit->set_text("#if DEBUG\n// a comment\n\t#else\n#end\n");
	highlighter->set_text_edit(text_edit);

	const Dictionary directive = highlighter->get_line_syntax_highlighting(0);
	REQUIRE(directive.has(0));
	CHECK(directive.size() == 1);

	const Dictionary indented = highlighter->get_line_syntax_highlighting(2);
	REQUIRE(indented.has(1));

	const Dictionary comment = highlighter->get_line_syntax_highlighting(1);
	REQUIRE(comment.has(0));

	const Color directive_color = Dictionary(directive[0])["color"];
	const Color indented_color = Dictionary(indented[1])["color"];
	const Color comment_color = Dictionary(comment[0])["color"];
	CHECK(directive_color == comment_color);
	CHECK(indented_color == comment_color);

	memdelete(text_edit);
}
#endif

#ifdef TOOLS_ENABLED
TEST_CASE("[Editor][Modules][Haxe] an empty block comment does not swallow the next line") {
	Ref<HaxeSyntaxHighlighter> highlighter;
	highlighter.instantiate();
	TextEdit *text_edit = memnew(TextEdit);
	text_edit->set_text("/**/\nvar x = 1;\n");
	highlighter->set_text_edit(text_edit);

	const Dictionary comment = highlighter->get_line_syntax_highlighting(0);
	REQUIRE(comment.has(0));
	const Color comment_color = Dictionary(comment[0])["color"];

	const Dictionary next = highlighter->get_line_syntax_highlighting(1);
	REQUIRE(next.has(0));
	CHECK(Color(Dictionary(next[0])["color"]) != comment_color);

	memdelete(text_edit);
}
#endif

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][Haxe] syntax highlighter targets the Haxe language") {
	Ref<HaxeSyntaxHighlighter> highlighter;
	highlighter.instantiate();
	CHECK(highlighter->_get_name() == "Haxe");
	CHECK(highlighter->_get_supported_languages().has("Haxe"));

	Ref<EditorSyntaxHighlighter> clone = highlighter->_create();
	REQUIRE(clone.is_valid());
	CHECK(clone->_get_name() == "Haxe");
}
#endif

#ifdef TOOLS_ENABLED
static String write_zip_entry(const String &p_dir, const String &p_name, const String &p_entry, const String &p_payload) {
	const String path = p_dir.path_join(p_name);
	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	zipFile archive = zipOpen2(path.utf8().get_data(), APPEND_STATUS_CREATE, nullptr, &io);
	ERR_FAIL_NULL_V(archive, String());
	const CharString entry = p_entry.utf8();
	const CharString payload = p_payload.utf8();
	ERR_FAIL_COND_V(zipOpenNewFileInZip(archive, entry.get_data(), nullptr, nullptr, 0, nullptr, 0, nullptr, Z_DEFLATED, Z_BEST_COMPRESSION) != ZIP_OK, String());
	ERR_FAIL_COND_V(zipWriteInFileInZip(archive, payload.get_data(), payload.length()) != ZIP_OK, String());
	ERR_FAIL_COND_V(zipCloseFileInZip(archive) != ZIP_OK, String());
	ERR_FAIL_COND_V(zipClose(archive, nullptr) != ZIP_OK, String());
	return path;
}

TEST_CASE("[Editor][Modules][Haxe] Android templates are searched through their archives") {
	const String dir = make_scratch_dir();
	const String elf = String::chr(0x7f) + "ELF";
	const String pe = "MZ";
	const String filler = String("x").repeat(40000);
	const String payload = elf + filler + "HaxeScript" + filler;
	const String haxe_apk = write_zip_entry(dir, "haxe.apk", "lib/arm64-v8a/libGodotAndroid.so", payload);
	const String stock_apk = write_zip_entry(dir, "stock.apk", "lib/arm64-v8a/libGodotAndroid.so", elf + filler);
	const String haxe_aar = write_zip_entry(dir, "haxe.aar", "jni/arm64-v8a/libGodotAndroid.so", payload);
	const String haxe_macos = write_zip_entry(dir, "haxe_macos.zip", "macos_template.app/Contents/MacOS/macos_template", elf + filler + "HaxeScript");
	const String haxe_windows = write_zip_entry(dir, "haxe_windows.zip", "godot.windows.template_release.x86_64.exe", pe + filler + "HaxeScript");
	const String host_binary = write_source(dir, "godot.linuxbsd.template_release.x86_64", "ELF payload HaxeScript\n");
	const String empty_binary = write_source(dir, "godot.stock", "ELF payload without the module\n");
	REQUIRE_FALSE(haxe_apk.is_empty());

	const Vector<uint8_t> raw = FileAccess::get_file_as_bytes(haxe_apk);
	REQUIRE(raw.size() < payload.utf8().length());
	bool raw_has_marker = false;
	const char marker[] = "HaxeScript";
	for (int i = 0; i + (int)strlen(marker) <= raw.size(); i++) {
		if (memcmp(raw.ptr() + i, marker, strlen(marker)) == 0) {
			raw_has_marker = true;
			break;
		}
	}
	CHECK_FALSE(raw_has_marker);

	CHECK(HaxeExportPlugin::template_contains_haxe(haxe_apk));
	CHECK(HaxeExportPlugin::template_contains_haxe(haxe_aar));
	CHECK_FALSE(HaxeExportPlugin::template_contains_haxe(stock_apk));
	CHECK(HaxeExportPlugin::template_contains_haxe(haxe_macos));
	CHECK(HaxeExportPlugin::template_contains_haxe(haxe_windows));
	CHECK_FALSE(HaxeExportPlugin::template_contains_haxe(write_zip_entry(dir, "assets.zip", "icon.svg", "HaxeScript")));
	CHECK(HaxeExportPlugin::template_contains_haxe(host_binary));
	CHECK_FALSE(HaxeExportPlugin::template_contains_haxe(empty_binary));
	CHECK_FALSE(HaxeExportPlugin::template_contains_haxe(dir.path_join("absent.apk")));
	CHECK(HaxeExportPlugin::template_contains_haxe(dir));

	remove_scratch_dir(dir);
}

TEST_CASE("[Editor][Modules][Haxe] the host API version of an export template is checked") {
	const String executable = OS::get_singleton()->get_executable_path();
	CHECK(HaxeExportPlugin::template_host_abi_matches(executable));
	CHECK(HaxeExportPlugin::template_declares_host_abi(executable));

	const String dir = make_scratch_dir();
	const String matching = write_source(dir, "matches.bin", String("ELF ") + HXGODOT_TEMPLATE_ABI_MARKER + " tail\n");
	const String other = write_source(dir, "other.bin", "ELF hxgodot-abi=999; tail\n");
	const String older = write_source(dir, "older.bin", "ELF payload HaxeScript, no marker\n");
	CHECK_FALSE(HaxeExportPlugin::template_host_abi_matches(other));
	CHECK(HaxeExportPlugin::template_declares_host_abi(other));
	CHECK_FALSE(HaxeExportPlugin::template_host_abi_matches(older));
	CHECK_FALSE(HaxeExportPlugin::template_declares_host_abi(older));
	CHECK(HaxeExportPlugin::template_host_abi_matches(matching));
	CHECK_FALSE(HaxeExportPlugin::template_host_abi_matches(write_source(dir, "long.bin", "ELF hxgodot-abi=40; tail\n")));

	remove_scratch_dir(dir);
}
#endif

#ifdef TOOLS_ENABLED
TEST_CASE("[Editor][Modules][Haxe] a web template's thread variant is read from its JavaScript") {
	const String dir = make_scratch_dir();
	const String threaded = write_zip_entry(dir, "threaded.zip", "godot.js",
			"var f = wasmExports[\"_emscripten_dlsync_threads\"];");
	const String single = write_zip_entry(dir, "single.zip", "godot.js",
			"var mode = \"single-threaded\";");
	const String no_js = write_zip_entry(dir, "side-only.zip", "godot.side.wasm", "Godot");
	const String missing = dir.path_join("missing.zip");
	REQUIRE_FALSE(threaded.is_empty());

	CHECK(HaxeExportPlugin::web_template_threads(threaded) == 1);
	CHECK(HaxeExportPlugin::web_template_threads(single) == 0);
	CHECK(HaxeExportPlugin::web_template_threads(no_js) == -1);
	CHECK(HaxeExportPlugin::web_template_threads(missing) == -1);

	remove_scratch_dir(dir);
}
#endif

TEST_CASE("[Modules][Haxe] editing one script does not reparse the whole project") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Base.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"}\n");
	const String base_path = dir.path_join("game").path_join("Base.hx");
	const String child_path = write_source(dir.path_join("game"), "Child.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"import game.Base;\n"
			"class Child extends Base {\n"
			"\t@:export var speed:Float = 3.0;\n"
			"}\n");
	SourceDirScope scope(dir);

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(child_path, info));
	const uint64_t rebuilds = HaxeProject::get_index_rebuild_count();

	Ref<HaxeScript> child;
	child.instantiate();
	child->set_path(child_path, true);
	REQUIRE(child->is_valid());
	for (int i = 0; i < 3; i++) {
		HaxeProject::invalidate(base_path);
		REQUIRE(child->reload() == OK);
	}

	CHECK(HaxeProject::get_index_rebuild_count() == rebuilds);
	CHECK(child->get_native_base_type() == "Node2D");

	remove_scratch_dir(dir);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][Haxe] an unsaved base edit refreshes inherited exports") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("game"), "Base.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"}\n");
	const String base_path = dir.path_join("game").path_join("Base.hx");
	const String child_path = write_source(dir.path_join("game"), "Child.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"import game.Base;\n"
			"class Child extends Base {\n"
			"\t@:export var speed:Float = 3.0;\n"
			"}\n");
	SourceDirScope scope(dir);

	Ref<HaxeScript> base;
	base.instantiate();
	base->set_path(base_path, true);
	REQUIRE(base->is_valid());

	Ref<HaxeScript> child;
	child.instantiate();
	child->set_path(child_path, true);
	REQUIRE(child->is_valid());

	Node *node = memnew(Node);
	PlaceHolderScriptInstance *placeholder = child->placeholder_instance_create(node);
	REQUIRE(placeholder != nullptr);
	node->set_script_instance(placeholder);

	auto placeholder_names = [&]() {
		List<PropertyInfo> properties;
		placeholder->get_property_list(&properties);
		HashSet<String> names;
		for (const PropertyInfo &property : properties) {
			names.insert(property.name);
		}
		return names;
	};

	CHECK(placeholder_names().has("health"));
	CHECK_FALSE(placeholder_names().has("armor"));

	base->set_source_code(
			"package game;\n"
			"import godot.Node2D;\n"
			"class Base extends Node2D {\n"
			"\t@:export var health:Int = 25;\n"
			"\t@:export var armor:Int = 5;\n"
			"}\n");
	base->update_exports();

	const HashSet<String> after = placeholder_names();
	CHECK(after.has("health"));
	CHECK(after.has("armor"));

	memdelete(node);
	remove_scratch_dir(dir);
}
#endif

namespace {

class PackagedMetadataScope {
public:
	PackagedMetadataScope() {
		HaxeProject::set_packaged_metadata_for_testing(true);
		HaxeProject::reset_packaged_metadata_state();
		HaxeProject::invalidate();
	}

	~PackagedMetadataScope() {
		HaxeProject::set_packaged_metadata_for_testing(false);
		HaxeProject::reset_packaged_metadata_state();
		HaxeProject::invalidate();
	}
};

} //namespace

TEST_CASE("[Modules][Haxe] an exported game reads script metadata without the source") {
	const String dir = make_scratch_dir();
	const String path = write_source(dir, "Probe.hx",
			"package game;\n"
			"import godot.Node2D;\n"
			"class Probe extends Node2D {\n"
			"\t@:export var speed:Float = 1.5;\n"
			"\t@:export var armor:Int = 5;\n"
			"\t@:getNode(\"Ch2_Cafe/Main\")\n"
			"\tvar cafeMain:Node2D;\n"
			"\t@:signal function health_changed(value:Int):Void {}\n"
			"}\n");
	SourceDirScope scope(dir);

	const String document = HaxeProject::serialize_script_metadata();
	{
		JSON json;
		REQUIRE(json.parse(document) == OK);
		Dictionary root = json.get_data();
		REQUIRE(root.has("scripts"));
		Dictionary scripts = root["scripts"];
		REQUIRE(scripts.has(path));
	}

	(void)write_source(dir, "Probe.hx", "\n");
	const String manifest = dir.path_join("scripts.json");
	{
		Ref<FileAccess> file = FileAccess::open(manifest, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string(document);
	}

	PackagedMetadataScope state;
	REQUIRE(HaxeProject::load_script_metadata(manifest));

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(path, info));
	CHECK(info.name == "Probe");
	CHECK(info.base == "Node2D");

	HashSet<String> members;
	for (const HaxeMemberInfo &member : info.members) {
		members.insert(member.name);
	}
	CHECK(members.has("speed"));
	CHECK(members.has("armor"));

	const HaxeFunctionInfo *signal = info.find_function("health_changed");
	REQUIRE(signal != nullptr);
	CHECK(signal->is_signal);

	const HaxeMemberInfo *cafe_main = info.find_variable("cafeMain");
	REQUIRE(cafe_main != nullptr);
	CHECK(cafe_main->node_path == "Ch2_Cafe/Main");

	Ref<HaxeScript> script;
	script.instantiate();
	CHECK(script->load_source_code(path) == OK);
	REQUIRE(script->is_valid());
	CHECK(script->get_native_base_type() == "Node2D");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a build with no packaged manifest is not an exported game") {
	HaxeProject::set_packaged_metadata_for_testing(false);
	HaxeProject::reset_packaged_metadata_state();
	CHECK_FALSE(HaxeProject::uses_packaged_metadata());
	HaxeProject::set_packaged_metadata_for_testing(false);
	HaxeProject::reset_packaged_metadata_state();
}

TEST_CASE("[Modules][Haxe] an exported game does not scan the on-disk library index") {
	const String dir = make_scratch_dir();
	const String haxelib_root = dir.path_join("haxelib");
	const String version_root = haxelib_root.path_join("mylib").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json",
			"{\n"
			"\t\"name\": \"mylib\",\n"
			"\t\"classPath\": \"src\"\n"
			"}\n");
	(void)write_source(version_root.path_join("src").path_join("mylib"), "Widget.hx",
			"package mylib;\n"
			"class Widget {\n"
			"\tpublic var label:String;\n"
			"}\n");

	HaxelibDirScope scope(haxelib_root);

	HaxeLibraryIndex *libraries = HaxeLibraryIndex::get_singleton();
	REQUIRE(libraries->ensure_indexed());
	CHECK(libraries->has_type("mylib.Widget"));

	{
		PackagedMetadataScope state;
		libraries->invalidate();
		CHECK_FALSE(libraries->ensure_indexed());
		CHECK_FALSE(libraries->has_type("mylib.Widget"));
	}

	libraries->invalidate();
	REQUIRE(libraries->ensure_indexed());
	CHECK(libraries->has_type("mylib.Widget"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] Android libraries use the name the linker resolves") {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool had_name = settings->has_setting("application/config/name");
	const Variant previous = had_name ? settings->get_setting("application/config/name") : Variant();
	settings->set_setting("application/config/name", "9lives.game");

	CHECK(HaxeProject::get_library_file_name("arm64-v8a") == "libG9lives_game.so");
	CHECK(HaxeProject::get_android_library_soname() == "libG9lives_game.so");
	const String versioned = HaxeProject::get_versioned_library_path(true, false, "0123456789abcdef", "arm64-v8a");
	CHECK(versioned.get_file() == "libG9lives_game.so");
	CHECK(versioned.get_base_dir().get_file() == "0123456789ab");
	CHECK(HaxeProject::get_hxcpp_output_file_name("arm64-v8a") == "libG9lives_game-64.so");
	CHECK(HaxeProject::get_hxcpp_output_file_name("armeabi-v7a") == "libG9lives_game-v7.so");
	CHECK(HaxeProject::get_hxcpp_output_file_name("x86") == "libG9lives_game-x86.so");
	CHECK(HaxeProject::get_hxcpp_output_file_name("x86_64") == "libG9lives_game-x86_64.so");
	CHECK(HaxeProject::get_hxcpp_output_file_name() == HaxeProject::get_library_file_name());
	CHECK(HaxeProject::get_output_library_path(true, false, "arm64-v8a").get_file() == "libG9lives_game-64.so");
	CHECK(HaxeProject::get_output_library_path(true, false, "arm64-v8a").get_base_dir().get_file() == "cpp");
	CHECK(HaxeProject::get_config_dir(false, false, "arm64-v8a").contains("android"));
	CHECK(HaxeProject::get_config_dir(false, false, "x86_64") != HaxeProject::get_config_dir(false, false, "arm64-v8a"));
	CHECK_FALSE(HaxeProject::get_library_file_name().begins_with("lib"));

	const Vector<String> arm64 = HaxeBuild::android_compiler_defines("arm64-v8a", "/opt/android-ndk");
	CHECK(arm64.has("android"));
	CHECK(arm64.has("HXCPP_ARM64"));
	CHECK(arm64.has("PLATFORM=android-24"));
	CHECK(arm64.has("ANDROID_NDK_ROOT=/opt/android-ndk"));
	CHECK_FALSE(arm64.has("HXCPP_ARMV7"));

	const Vector<String> armv7 = HaxeBuild::android_compiler_defines("armeabi-v7a", String());
	CHECK(armv7.has("HXCPP_ARMV7"));
	CHECK_FALSE(armv7.has("HXCPP_ARM64"));

	CHECK(HaxeBuild::android_compiler_defines("mips", String()).is_empty());

	if (had_name) {
		settings->set_setting("application/config/name", previous);
	} else {
		settings->clear("application/config/name");
	}
}

TEST_CASE("[Modules][Haxe] iOS builds a static archive the export links into the app") {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool had_name = settings->has_setting("application/config/name");
	const Variant previous = had_name ? settings->get_setting("application/config/name") : Variant();
	settings->set_setting("application/config/name", "9lives.game");

	CHECK(HaxeProject::is_ios_target(HaxeProject::IOS_TARGET));
	CHECK(HaxeProject::get_library_file_name(HaxeProject::IOS_TARGET) == "G9lives_game.a");
	CHECK(HaxeProject::get_hxcpp_output_file_name(HaxeProject::IOS_TARGET) == "G9lives_game.iphoneos-64.a");
	const String versioned = HaxeProject::get_versioned_library_path(true, false, "0123456789abcdef", HaxeProject::IOS_TARGET);
	CHECK(versioned.get_file() == "G9lives_game.a");
	CHECK(versioned.get_base_dir().get_file() == "0123456789ab");
	CHECK(HaxeProject::get_output_library_path(true, false, HaxeProject::IOS_TARGET).get_base_dir().get_file() == "cpp");
	CHECK(HaxeProject::get_config_dir(false, false, HaxeProject::IOS_TARGET).contains("ios"));
	CHECK_FALSE(HaxeProject::get_config_dir(false, false, HaxeProject::IOS_TARGET).contains("android"));

	const Vector<String> defines = HaxeBuild::ios_compiler_defines(false);
	CHECK(defines.has("ios"));
	CHECK(defines.has("HXCPP_ARM64"));
	CHECK_FALSE(defines.has("simulator"));
	CHECK_FALSE(defines.has("dll_export"));
	CHECK_FALSE(defines.has("dll_link"));

	const Vector<String> simulator = HaxeBuild::ios_compiler_defines(true);
	CHECK(simulator.has("ios"));
	CHECK(simulator.has("simulator"));
	CHECK(simulator.has("HXCPP_M64"));
	CHECK(simulator.has("HXCPP_ARM64"));
	CHECK(HaxeProject::is_ios_target(HaxeProject::IOS_SIMULATOR_TARGET));
	CHECK(HaxeProject::is_ios_simulator_target(HaxeProject::IOS_SIMULATOR_TARGET));
	CHECK_FALSE(HaxeProject::is_ios_simulator_target(HaxeProject::IOS_TARGET));
	CHECK(HaxeProject::get_hxcpp_output_file_name(HaxeProject::IOS_SIMULATOR_TARGET) == "G9lives_game.iphonesim-64.a");
	CHECK(HaxeProject::get_library_file_name(HaxeProject::IOS_SIMULATOR_TARGET) == "G9lives_game-simulator.a");
	CHECK(HaxeProject::get_config_dir(false, false, HaxeProject::IOS_SIMULATOR_TARGET).contains("ios-simulator"));

	if (had_name) {
		settings->set_setting("application/config/name", previous);
	} else {
		settings->clear("application/config/name");
	}
}

TEST_CASE("[Modules][Haxe] reload on save is on by default") {
	CHECK(ProjectSettings::get_singleton()->has_setting(HaxeProject::SETTING_RELOAD_ON_SAVE));
	CHECK(HaxeProject::reload_on_save());
}

TEST_CASE("[Modules][Haxe] the solution file is a checked hxml file") {
	const String path = HaxeProject::get_solution_path();
	CHECK(path.ends_with(".hxml"));

	const bool existed = FileAccess::exists(path);
	String previous;
	if (existed) {
		previous = FileAccess::get_file_as_string(path);
	}
	DirAccess::remove_absolute(path);
	CHECK_FALSE(HaxeProject::has_solution());
	String error;
	CHECK_FALSE(HaxeProject::check_solution_file(error));
	CHECK(error.contains("Create Solution"));

	ProjectSettings *settings = ProjectSettings::get_singleton();
	const PackedStringArray previous_defines = settings->get_setting(HaxeProject::SETTING_DEFINES);
	PackedStringArray defines;
	defines.push_back("SOLUTION_CHECK=1");
	settings->set_setting(HaxeProject::SETTING_DEFINES, defines);
	const String solution = HaxeProject::serialize_solution();
	CHECK(solution.contains("-cp"));
	CHECK(solution.contains("-dce"));
	CHECK(solution.contains("SOLUTION_CHECK=1"));
	settings->set_setting(HaxeProject::SETTING_DEFINES, previous_defines);
	HaxeProject::register_project_settings();

	CHECK_EQ(HaxeProject::write_solution_file(), OK);
	CHECK(HaxeProject::has_solution());
	CHECK(FileAccess::get_file_as_string(path).contains("-cp"));
	CHECK(HaxeProject::check_solution_file(error));

	{
		Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("# comments only\n");
	}
	CHECK_FALSE(HaxeProject::check_solution_file(error));

	if (existed) {
		Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
		if (file.is_valid()) {
			file->store_string(previous);
		}
	} else {
		DirAccess::remove_absolute(path);
	}
}

TEST_CASE("[Modules][Haxe] compiler defines and extra arguments survive a project settings save") {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const PackedStringArray previous_defines = settings->get_setting(HaxeProject::SETTING_DEFINES);
	const PackedStringArray previous_arguments = settings->get_setting(HaxeProject::SETTING_EXTRA_ARGS);

	PackedStringArray defines;
	defines.push_back("hxscript_allow_hxcpp");
	defines.push_back("hxscript_keep=StringTools,haxe.ds.StringMap");
	PackedStringArray arguments;
	arguments.push_back("--macro keep('IntIterator')");
	settings->set_setting(HaxeProject::SETTING_DEFINES, defines);
	settings->set_setting(HaxeProject::SETTING_EXTRA_ARGS, arguments);

	HaxeProject::register_project_settings();

	const String save_path = OS::get_singleton()->get_temp_path().path_join("haxe_project_settings_save_test.godot");
	CHECK_EQ(settings->save_custom(save_path), OK);
	const String saved = FileAccess::get_file_as_string(save_path);
	CHECK(saved.contains("compiler/defines="));
	CHECK(saved.contains("hxscript_allow_hxcpp"));
	CHECK(saved.contains("hxscript_keep=StringTools,haxe.ds.StringMap"));
	CHECK(saved.contains("compiler/extra_arguments="));
	CHECK_MESSAGE(saved.contains("IntIterator"), saved);
	CHECK(saved.contains("--macro"));
	DirAccess::remove_absolute(save_path);

	settings->set_setting(HaxeProject::SETTING_DEFINES, previous_defines);
	settings->set_setting(HaxeProject::SETTING_EXTRA_ARGS, previous_arguments);
	HaxeProject::register_project_settings();
}

TEST_CASE("[Modules][Haxe] the external editor command substitutes its placeholders") {
	const String file = "res://source/Main.hx";

	const Vector<String> code = HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_VSCODE, String(), String(), file, 12, 4);
	REQUIRE(code.size() == 3);
	CHECK(code[0] == "code");
	CHECK(code[1] == "--goto");
	CHECK(code[2].ends_with("Main.hx:12:4"));

	const Vector<String> code_file = HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_VSCODE, String(), String(), file, 0, 0);
	REQUIRE(code_file.size() == 2);
	CHECK(code_file[1].ends_with("Main.hx"));

	const Vector<String> rider = HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_RIDER, String(), String(), file, 7, 0);
	REQUIRE(rider.size() == 4);
	CHECK(rider[0] == "rider");
	CHECK(rider[1] == "--line");
	CHECK(rider[2] == "7");
	CHECK(rider[3].ends_with("Main.hx"));

	const Vector<String> custom = HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_CUSTOM, "/opt/ide", "--open \"{file}\" --line {line}:{col} --project {project}", file, 3, 9);
	REQUIRE(custom.size() == 7);
	CHECK(custom[0] == "/opt/ide");
	CHECK(custom[1] == "--open");
	CHECK(custom[2].ends_with("Main.hx"));
	CHECK(custom[3] == "--line");
	CHECK(custom[4] == "3:9");
	CHECK(custom[5] == "--project");
	CHECK_FALSE(custom[6].is_empty());

	CHECK(HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_NONE, String(), String(), file, 1, 1).is_empty());
	CHECK(HaxeProject::external_editor_command(HaxeProject::EXTERNAL_EDITOR_CUSTOM, "", "{file}", file, 1, 1).is_empty());
}

TEST_CASE("[Modules][Haxe] a desktop build pins the architecture of the host") {
	const Vector<String> defines = HaxeBuild::host_arch_defines();
	REQUIRE(defines.size() == 2);
	CHECK(defines[0] == "-D");
#if defined(_M_ARM64) || defined(__aarch64__) || defined(__arm64__)
	CHECK(defines[1] == "HXCPP_ARM64");
#elif defined(_WIN64) || defined(__x86_64__) || defined(__amd64__) || defined(__LP64__)
	CHECK(defines[1] == "HXCPP_M64");
#else
	CHECK(defines[1] == "HXCPP_M32");
#endif

	if (!HaxeSupport::is_available()) {
		return;
	}

	const String dir = make_scratch_dir();
	(void)write_source(dir, "Main.hx",
			"package;\n"
			"import godot.Node;\n"
			"class Main extends Node {\n"
			"}\n");
	SourceDirScope scope(dir);

	Vector<HaxeBuild::Library> libraries;
	Vector<HaxeClassInfo> classes;
	Vector<Pair<String, String>> mappings;
	const Vector<String> arguments = HaxeBuild::collect_arguments(true, false, libraries, classes, mappings);

	bool pinned = false;
	for (int i = 0; i + 1 < arguments.size(); i++) {
		if (arguments[i] == "-D" && arguments[i + 1] == defines[1]) {
			pinned = true;
		}
	}
	CHECK(pinned);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a GDScript class is parsed into the shared class description") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name Hud\n"
					"extends Node2D\n"
					"\n"
					"signal died\n"
					"const MAX_HEALTH = 100\n"
					"static var shared_count: int = 0\n"
					"@export var health: int = 10\n"
					"var label: String = \"x\"\n"
					"var weights: Array[float]\n"
					"var tail := \"a\"\n"
					"\n"
					"static func create_hud(p: int) -> Hud:\n"
					"\treturn null\n"
					"func refresh(amount: float, scale: float = 2.0, unused) -> void:\n"
					"\tpass\n",
					"res://hud.gd", info) == OK);
	CHECK(info.valid);
	CHECK(info.name == "Hud");
	CHECK(info.base == "Node2D");

	const HaxeFunctionInfo *create = info.find_function("create_hud");
	REQUIRE(create != nullptr);
	CHECK(create->is_static);
	CHECK(create->return_type == "Hud");
	REQUIRE(create->arguments.size() == 1);
	CHECK(create->arguments[0].name == "p");
	CHECK(create->arguments[0].type == "Int");
	CHECK_FALSE(create->arguments[0].optional);

	const HaxeFunctionInfo *refresh = info.find_function("refresh");
	REQUIRE(refresh != nullptr);
	CHECK_FALSE(refresh->is_static);
	CHECK(refresh->return_type == "Void");
	REQUIRE(refresh->arguments.size() == 3);
	CHECK(refresh->arguments[0].type == "Float");
	CHECK_FALSE(refresh->arguments[0].optional);
	CHECK(refresh->arguments[1].optional);
	CHECK(refresh->arguments[2].type == "Dynamic");

	const HaxeMemberInfo *health = info.find_variable("health");
	REQUIRE(health != nullptr);
	CHECK(health->type == "Int");
	CHECK(health->exported);
	CHECK(info.find_member("health") != nullptr);

	const HaxeMemberInfo *shared = info.find_variable("shared_count");
	REQUIRE(shared != nullptr);
	CHECK(shared->is_static);
	CHECK(shared->type == "Int");
	CHECK_FALSE(shared->constant);

	const HaxeMemberInfo *max_health = info.find_variable("MAX_HEALTH");
	REQUIRE(max_health != nullptr);
	CHECK(max_health->is_static);
	CHECK(max_health->constant);
	CHECK(max_health->type == "Int");

	const HaxeMemberInfo *weights = info.find_variable("weights");
	REQUIRE(weights != nullptr);
	CHECK(weights->type == "Array<Float>");

	const HaxeMemberInfo *tail = info.find_variable("tail");
	REQUIRE(tail != nullptr);
	CHECK(tail->type == "String");

	const HaxeMemberInfo *died = info.find_variable("died");
	REQUIRE(died != nullptr);
	CHECK(died->type == "godot.Signal");
}

TEST_CASE("[Modules][Haxe] a GDScript property block is not part of the member type") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name LilySprite\n"
					"extends Sprite2D\n"
					"var frames: AtlasFrames:\n"
					"\tget:\n"
					"\t\treturn atlasFrames\n"
					"\tset(value):\n"
					"\t\tatlasFrames = value\n"
					"var speed: float:\n"
					"\tget = _get_speed, set = _set_speed\n"
					"var count: int = 0\n"
					"var labels: Array[AtlasFrames]\n",
					"res://lily_sprite.gd", info) == OK);
	CHECK(info.valid);

	const HaxeMemberInfo *frames = info.find_variable("frames");
	REQUIRE(frames != nullptr);
	CHECK(frames->type == "AtlasFrames");

	const HaxeMemberInfo *speed = info.find_variable("speed");
	REQUIRE(speed != nullptr);
	CHECK(speed->type == "Float");

	const HaxeMemberInfo *count = info.find_variable("count");
	REQUIRE(count != nullptr);
	CHECK(count->type == "Int");

	const HaxeMemberInfo *labels = info.find_variable("labels");
	REQUIRE(labels != nullptr);
	CHECK(labels->type == "Array<AtlasFrames>");
}

TEST_CASE("[Modules][Haxe] a GDScript stub dispatches through the engine bindings") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name Hud\n"
					"extends Node2D\n"
					"@export var health: int = 10\n"
					"static var shared_count: int = 0\n"
					"const MAX_HEALTH = 100\n"
					"static func create_hud(p: int) -> Hud:\n"
					"\treturn null\n"
					"func refresh(amount: float, scale: float = 2.0) -> void:\n"
					"\tpass\n",
					"res://hud.gd", info) == OK);

	HaxeGDScriptEntry entry;
	entry.name = "Hud";
	entry.path = "res://hud.gd";
	entry.declared_base = "Node2D";
	entry.native_base = "Node2D";
	entry.stub_base = "godot.Node2D";

	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);
	CHECK(stub.contains("class Hud extends godot.Node2D"));
	CHECK(stub.contains("static function create_hud(p:Int):Hud"));
	CHECK(stub.contains("hxgodot.Native.call(__hxgodotScript().__hxgodotId, \"create_hud\", [p])"));
	CHECK(stub.contains("function refresh(amount:Float, ?scale:Float):Void"));
	CHECK(stub.contains("hxgodot.Native.call(__hxgodotId, \"refresh\", __args)"));
	CHECK(stub.contains("while (__args.length > 0 && __args[__args.length - 1] == null)"));
	CHECK(stub.contains("public var health(get, set):Int"));
	CHECK(stub.contains("hxgodot.Native.getProperty(__hxgodotId, \"health\")"));
	CHECK(stub.contains("hxgodot.Native.setProperty(__hxgodotId, \"health\", value)"));
	CHECK(stub.contains("public static var shared_count(get, set):Int"));
	CHECK(stub.contains("hxgodot.Native.setProperty(__hxgodotScript().__hxgodotId, \"shared_count\", value)"));
	CHECK(stub.contains("public static var MAX_HEALTH(get, never):Int"));
	CHECK_FALSE(stub.contains("static function set_MAX_HEALTH"));

	HashSet<String> reserved_refresh;
	reserved_refresh.insert("refresh");
	const String trimmed = generate_gdscript_stub(entry, info, reserved_refresh);
	CHECK_FALSE(trimmed.contains("function refresh"));
}

TEST_CASE("[Modules][Haxe] a GDScript identifier that is a Haxe keyword is renamed in the stub") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name DialogApi\n"
					"extends Node\n"
					"var function: int = 0\n"
					"func connectSelectionToFunction(index: int, function: Callable) -> void:\n"
					"\tpass\n",
					"res://dialog_api.gd", info) == OK);

	HaxeGDScriptEntry entry;
	entry.name = "DialogApi";
	entry.path = "res://dialog_api.gd";
	entry.declared_base = "Node";
	entry.native_base = "Node";
	entry.stub_base = "godot.Node";

	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);
	CHECK(stub.contains("function connectSelectionToFunction(index:Int, function_:godot.Callable):Void"));
	CHECK(stub.contains("\"connectSelectionToFunction\", [index, function_]"));
	CHECK(stub.contains("public var function_(get, set):Int"));
	CHECK(stub.contains("getProperty(__hxgodotId, \"function\")"));
	CHECK_FALSE(stub.contains("function:godot.Callable"));
	CHECK_FALSE(stub.contains("public var function("));
}

TEST_CASE("[Modules][Haxe] a GDScript enum becomes a Haxe enum abstract") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name DialogApi\n"
					"extends Node\n"
					"enum DialogState { IDLE, TYPING, WAITING_INPUT, SELECTION }\n"
					"enum Multi {\n"
					"\tA,\n"
					"\tB = 5,\n"
					"\tC,\n"
					"}\n"
					"var state: DialogState = DialogState.IDLE\n",
					"res://dialog_api.gd", info) == OK);

	REQUIRE(info.enums.size() == 2);
	CHECK(info.enums[0].name == "DialogState");
	REQUIRE(info.enums[0].entries.size() == 4);
	CHECK(info.enums[0].entries[0] == "IDLE");
	CHECK(info.enums[1].name == "Multi");
	REQUIRE(info.enums[1].entries.size() == 3);
	CHECK(info.enums[1].entries[1] == "B = 5");

	const HaxeMemberInfo *state = info.find_variable("state");
	REQUIRE(state != nullptr);
	CHECK(state->type == "DialogState");

	HaxeGDScriptEntry entry;
	entry.name = "DialogApi";
	entry.path = "res://dialog_api.gd";
	entry.declared_base = "Node";
	entry.native_base = "Node";
	entry.stub_base = "godot.Node";

	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);
	CHECK(stub.contains("enum abstract DialogState(Int) {"));
	CHECK(stub.contains("\tvar IDLE;"));
	CHECK(stub.contains("\tvar WAITING_INPUT;"));
	CHECK(stub.contains("\tvar B = 5;"));
	CHECK(stub.contains("@:from public static inline function __hxgodotFromInt(value:Int):DialogState"));
	CHECK(stub.contains("@:to public inline function __hxgodotToInt():Int"));
	CHECK(stub.contains("public var state(get, set):DialogState"));
}

TEST_CASE("[Modules][Haxe] an unannotated GDScript return is Variant (Dynamic)") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name G\n"
					"extends Node\n"
					"func untyped():\n"
					"\treturn 42\n"
					"func annotated() -> void:\n"
					"\tpass\n"
					"func typed() -> int:\n"
					"\treturn 1\n",
					"res://g.gd", info) == OK);

	const HaxeFunctionInfo *untyped = info.find_function("untyped");
	REQUIRE(untyped != nullptr);
	CHECK(untyped->return_type == "Dynamic");
	CHECK_FALSE(untyped->is_coroutine);

	const HaxeFunctionInfo *annotated = info.find_function("annotated");
	REQUIRE(annotated != nullptr);
	CHECK(annotated->return_type == "Void");

	const HaxeFunctionInfo *typed = info.find_function("typed");
	REQUIRE(typed != nullptr);
	CHECK(typed->return_type == "Int");
}

TEST_CASE("[Modules][Haxe] a GDScript function that awaits is a coroutine") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name G\n"
					"extends Node\n"
					"func flat():\n"
					"\treturn 1\n"
					"func waits() -> void:\n"
					"\tawait get_tree().create_timer(1.0).timeout\n"
					"\tprint(\"done\")\n"
					"func mentions_only():\n"
					"\t# we await nothing here\n"
					"\treturn 2\n",
					"res://g.gd", info) == OK);

	const HaxeFunctionInfo *waits = info.find_function("waits");
	REQUIRE(waits != nullptr);
	CHECK(waits->is_coroutine);
	CHECK(waits->return_type == "Void");

	const HaxeFunctionInfo *flat = info.find_function("flat");
	REQUIRE(flat != nullptr);
	CHECK_FALSE(flat->is_coroutine);

	const HaxeFunctionInfo *mentions_only = info.find_function("mentions_only");
	REQUIRE(mentions_only != nullptr);
	CHECK_FALSE(mentions_only->is_coroutine);

	HaxeGDScriptEntry entry;
	entry.name = "G";
	entry.path = "res://g.gd";
	entry.declared_base = "Node";
	entry.native_base = "Node";
	entry.stub_base = "godot.Node";
	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);
	CHECK(stub.contains("function waits():hxgodot.Future<Dynamic>"));
	CHECK(stub.contains("hxgodot.Coroutine.toFuture("));
	CHECK(stub.contains("function flat():Dynamic"));
	CHECK(stub.contains("function mentions_only():Dynamic"));
}

TEST_CASE("[Modules][Haxe] a GDScript inner class becomes a stub type of its owner") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name Api\n"
					"extends RefCounted\n"
					"\n"
					"class ClosedEmitter extends RefCounted:\n"
					"\tenum State { OPEN, SHUT }\n"
					"\tsignal closed\n"
					"\tvar count: int = 0\n"
					"\n"
					"\tstatic func label() -> String:\n"
					"\t\treturn \"closed\"\n"
					"\n"
					"\tfunc release() -> void:\n"
					"\t\tpass\n"
					"\n"
					"class Nested:\n"
					"\tclass Deep:\n"
					"\t\tfunc ping() -> void:\n"
					"\t\t\tpass\n"
					"\n"
					"static var emitter: ClosedEmitter = ClosedEmitter.new()\n"
					"static func awaitClosed() -> void:\n"
					"\tawait emitter.closed\n",
					"res://api.gd", info) == OK);

	REQUIRE(info.functions.size() == 1);
	REQUIRE(info.variables.size() == 1);
	CHECK(info.variables[0].name == "emitter");
	CHECK(info.variables[0].type == "ClosedEmitter");
	REQUIRE(info.inner_classes.size() == 3);

	const HaxeInnerClassInfo *emitter = nullptr;
	const HaxeInnerClassInfo *nested = nullptr;
	const HaxeInnerClassInfo *deep = nullptr;
	for (const HaxeInnerClassInfo &inner : info.inner_classes) {
		if (inner.path == "ClosedEmitter") {
			emitter = &inner;
		} else if (inner.path == "Nested") {
			nested = &inner;
		} else if (inner.path == "Nested.Deep") {
			deep = &inner;
		}
	}
	REQUIRE(emitter != nullptr);
	REQUIRE(nested != nullptr);
	REQUIRE(deep != nullptr);
	CHECK(emitter->name == "ClosedEmitter");
	CHECK(emitter->declared_base == "RefCounted");
	CHECK(emitter->functions.size() == 2);
	CHECK(emitter->variables.size() == 2); // The signal and the variable.
	CHECK(emitter->enums.size() == 1);
	CHECK(nested->name == "Nested");
	CHECK(deep->name == "Nested_Deep");
	CHECK(deep->functions.size() == 1);

	const HaxeFunctionInfo *await_closed = info.find_function("awaitClosed");
	REQUIRE(await_closed != nullptr);
	CHECK(await_closed->is_coroutine);

	HaxeGDScriptEntry entry;
	entry.name = "Api";
	entry.path = "res://api.gd";
	entry.declared_base = "RefCounted";
	entry.native_base = "RefCounted";
	entry.stub_base = "godot.RefCounted";
	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);

	CHECK(stub.contains("public static var emitter(get, set):ClosedEmitter;"));
	CHECK(stub.contains("class ClosedEmitter extends godot.RefCounted {"));
	CHECK(stub.contains("public static inline var __hxgodotGdClass:String = \"ClosedEmitter\";"));
	CHECK(stub.contains("hxgodot.NativeObject.getInnerScript(__hxgodotGdPath, __hxgodotGdClass)"));
	CHECK(stub.contains("hxgodot.NativeObject.createInnerScriptWrapper(this, __hxgodotGdPath, __hxgodotGdClass, []);"));
	CHECK(stub.contains("function release():Void"));
	CHECK(stub.contains("static function label():String"));
	CHECK(stub.contains("return hxSignal(\"closed\")"));
	CHECK(stub.contains("enum abstract State(Int)"));
	CHECK(stub.contains("class Nested_Deep extends godot.RefCounted {"));
	CHECK(stub.contains("__hxgodotGdClass:String = \"Nested.Deep\";"));
}

TEST_CASE("[Modules][Haxe] a dotted GDScript type qualifies its engine owner") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name Cam\n"
					"extends Node\n"
					"func pan(pos: Vector2, trans: Tween.TransitionType) -> void:\n"
					"\tpass\n"
					"var tweens: Array[Tween.TransitionType]\n"
					"var side: Side\n"
					"var local: Character.Direction\n",
					"res://cam.gd", info) == OK);

	const HaxeFunctionInfo *pan = info.find_function("pan");
	REQUIRE(pan != nullptr);
	REQUIRE(pan->arguments.size() == 2);
	CHECK(pan->arguments[0].type == "godot.Vector2");
	CHECK(pan->arguments[1].type == "Int");

	const HaxeMemberInfo *tweens = info.find_variable("tweens");
	REQUIRE(tweens != nullptr);
	CHECK(tweens->type == "Array<Int>");

	const HaxeMemberInfo *side = info.find_variable("side");
	REQUIRE(side != nullptr);
	CHECK(side->type == "godot.GD.Side");

	const HaxeMemberInfo *local = info.find_variable("local");
	REQUIRE(local != nullptr);
	CHECK(local->type == "Character.Direction");
}

TEST_CASE("[Modules][Haxe] a GDScript stub gets a Haxe constructor") {
	HaxeClassInfo info;
	REQUIRE(parse_gdscript_source(
					"class_name Hero\n"
					"extends Node\n"
					"func _init(id: String = \"\", level: int = 1) -> void:\n"
					"\tpass\n"
					"func act() -> void:\n"
					"\tpass\n",
					"res://hero.gd", info) == OK);

	HaxeGDScriptEntry entry;
	entry.name = "Hero";
	entry.path = "res://hero.gd";
	entry.declared_base = "Node";
	entry.native_base = "Node";
	entry.stub_base = "godot.Node";

	HashSet<String> reserved;
	const String stub = generate_gdscript_stub(entry, info, reserved);
	CHECK(stub.contains("public function new(?id:String, ?level:Int):Void"));
	CHECK(stub.contains("super(hxgodot.NativeObject.SCRIPT_SENTINEL)"));
	CHECK(stub.contains("hxgodot.NativeObject.createScriptWrapper(this, __hxgodotGdPath, [id, level])"));
	CHECK_FALSE(stub.contains("function _init("));

	entry.stub_base = "GameRoom";
	HashSet<String> reserved_chained;
	const String chained = generate_gdscript_stub(entry, info, reserved_chained);
	CHECK_FALSE(chained.contains("public function new("));
	CHECK(chained.contains("function _init("));
}

TEST_CASE("[Modules][Haxe] completion and lookup see a GDScript global class") {
	const String dir = make_scratch_dir();
	const String gd_path = write_source(dir, "hud.gd",
			"class_name Hud\n"
			"extends Node2D\n"
			"signal died\n"
			"enum Direction { UP, DOWN, LEFT, RIGHT }\n"
			"@export var health: int = 10\n"
			"var label: String = \"x\"\n"
			"static func create_hud(p: int) -> Hud:\n"
			"\treturn null\n"
			"func refresh(amount: float) -> void:\n"
			"\tpass\n");
	GDScriptGlobalClassScope scope("Hud", "Node2D", gd_path);

	HaxeGDScriptLibrary *classes = HaxeGDScriptLibrary::get_singleton();
	REQUIRE(classes->ensure_indexed());
	CHECK(classes->has_type("Hud"));
	HaxeClassInfo info;
	REQUIRE(classes->get_type_info("Hud", info));
	CHECK(info.find_function("refresh") != nullptr);

	const String main_path = write_source(dir, "Main.hx",
			"package;\n"
			"import godot.Node2D;\n"
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t}\n"
			"}\n");

	const String mark = String::chr(0xFFFF);

	const HashSet<String> types = completion_names(
			"class Main {\n"
			"\tvar h:" +
			mark + "\n"
				   "}\n");
	CHECK(types.has("Hud"));

	const HashSet<String> static_members = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tHud." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(static_members.has("create_hud"));
	CHECK_FALSE(static_members.has("refresh"));

	const HashSet<String> instance = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tvar h:Hud;\n"
			"\t\th." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(instance.has("refresh"));
	CHECK(instance.has("health"));
	CHECK(instance.has("label"));
	CHECK(instance.has("died"));
	CHECK(instance.has("position"));
	CHECK_FALSE(instance.has("create_hud"));
	CHECK(static_members.has("Direction"));

	const HashSet<String> direction_values = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tHud.Direction." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(direction_values.has("UP"));
	CHECK(direction_values.has("DOWN"));
	CHECK_FALSE(direction_values.has("refresh"));

	const HashSet<String> import_class = completion_names("import Hu" + mark + "\n");
	CHECK(import_class.has("Hud"));

	const HashSet<String> import_enum = completion_names("import Hud." + mark + "\n");
	CHECK(import_enum.has("Direction"));

	const HashSet<String> imported_values = completion_names(
			"import Hud.Direction;\n"
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tvar d = " +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(imported_values.has("UP"));
	CHECK(imported_values.has("DOWN"));

	const HashSet<String> typed = completion_names(
			"class Main {\n"
			"\tfunction f() {\n"
			"\t\tget_node(\"Hero\", Hud)." +
			mark + "\n"
				   "\t}\n"
				   "}\n");
	CHECK(typed.has("refresh"));
	CHECK(typed.has("health"));

	const HashSet<String> untyped = completion_names(
			"class Main extends Node2D {\n"
			"\tfunction f() {\n"
			"\t\tget_node(\"Hero\")." +
					mark + "\n"
						   "\t}\n"
						   "}\n",
			main_path);
	CHECK(untyped.has("queue_free"));
	CHECK_FALSE(untyped.has("refresh"));

	ScriptLanguage::LookupResult result;
	REQUIRE(haxe_lookup_code("Hud.", "refresh", String(), nullptr, result) == OK);
	CHECK(result.type == ScriptLanguage::LOOKUP_RESULT_CLASS_METHOD);
	CHECK(result.script_path == gd_path);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the utility host resolves a GDScript class base") {
	const String dir = make_scratch_dir();
	const String gd_path = write_source(dir, "hud.gd",
			"class_name Hud\n"
			"extends Node2D\n"
			"func refresh() -> void:\n"
			"\tpass\n");
	GDScriptGlobalClassScope scope("Hud", "Node2D", gd_path);

	HxValue value = {};
	REQUIRE(HaxeRuntime::host_utility("class_parent", 0, "Hud", &value) == 0);
	REQUIRE(value.s != nullptr);
	CHECK(String::utf8(value.s) == "Node2D");

	HxValue engine = {};
	REQUIRE(HaxeRuntime::host_utility("class_parent", 0, "Node2D", &engine) == 0);
	REQUIRE(engine.s != nullptr);
	CHECK(String::utf8(engine.s) == "CanvasItem");

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a package prefix in code completes like an import") {
	const String dir = make_scratch_dir();
	(void)write_source(dir.path_join("pkg"), "Top.hx",
			"package pkg;\nclass Top {\n}\n");
	(void)write_source(dir.path_join("pkg").path_join("alpha"), "Beta.hx",
			"package pkg.alpha;\nclass Beta {\n}\n");
	(void)write_source(dir.path_join("pkg").path_join("alpha").path_join("gamma"), "Delta.hx",
			"package pkg.alpha.gamma;\nclass Delta {\n}\n");
	SourceDirScope scope(dir);

	const HashSet<String> root = completion_names(
			"class Other {\n\tfunction f() {\n\t\tpkg." + String::chr(0xFFFF) + "\n\t}\n}\n");
	CHECK(root.has("alpha"));
	CHECK(root.has("Top"));
	CHECK_FALSE(root.has("pkg.Top"));

	const HashSet<String> nested = completion_names(
			"class Other {\n\tfunction f() {\n\t\tpkg.alpha." + String::chr(0xFFFF) + "\n\t}\n}\n");
	CHECK(nested.has("Beta"));
	CHECK(nested.has("gamma"));
	CHECK_FALSE(nested.has("pkg.alpha.Beta"));

	const HashSet<String> unknown = completion_names(
			"class Other {\n\tfunction f() {\n\t\tnotAPackage." + String::chr(0xFFFF) + "\n\t}\n}\n");
	CHECK(unknown.is_empty());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a project class extends a library class") {
	const String dir = make_scratch_dir();
	const String haxelib_root = dir.path_join("haxelib");
	const String version_root = haxelib_root.path_join("mylib").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json",
			"{\n\t\"name\": \"mylib\",\n\t\"classPath\": \"src\"\n}\n");
	(void)write_source(version_root.path_join("src").path_join("mylib"), "BaseThing.hx",
			"package mylib;\n"
			"import godot.Node2D;\n"
			"@:globalClass\n"
			"class BaseThing extends Node2D {\n"
			"\t@:export var hp:Int = 3;\n"
			"\tpublic var helper:String;\n"
			"\toverride function _ready():Void {}\n"
			"\tpublic function libraryMethod():Void {}\n"
			"}\n");
	const String project_dir = dir.path_join("source");
	const String bar_path = write_source(project_dir, "Bar.hx",
			"package;\n"
			"import mylib.BaseThing;\n"
			"class Bar extends BaseThing {\n"
			"\t@:export var speed:Float = 1.0;\n"
			"\tpublic function ownMethod():Void {}\n"
			"}\n");
	HaxelibDirScope lib_scope(haxelib_root);
	SourceDirScope src_scope(project_dir);

	HaxeClassInfo base_info;
	REQUIRE(HaxeProject::resolve_class_info_by_name("mylib.BaseThing", base_info));
	CHECK(base_info.base == "Node2D");
	CHECK(base_info.is_global_class);
	HaxeClassInfo project_only;
	CHECK_FALSE(HaxeProject::get_class_info_by_name("mylib.BaseThing", project_only));

	HaxeClassInfo bar_info;
	REQUIRE(HaxeProject::get_class_info(bar_path, bar_info));
	CHECK(HaxeProject::resolve_native_base(bar_info) == "Node2D");

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(bar_path) == OK);
	REQUIRE(script->is_valid());

	CHECK(script->get_base_script().is_null());

	HashSet<String> names;
	List<PropertyInfo> properties;
	script->get_script_property_list(&properties);
	for (const PropertyInfo &property : properties) {
		names.insert(property.name);
	}
	CHECK(names.has("speed"));
	CHECK(names.has("hp"));
	CHECK_FALSE(names.has("helper"));

	Variant value;
	CHECK(script->get_property_default_value("hp", value));
	CHECK((int)value == 3);
	CHECK(script->get_member_line("hp") > 0);

	const Vector<String> library_scripts = HaxeProject::get_library_script_classes();
	CHECK(library_scripts.has("mylib.BaseThing"));
	CHECK(library_scripts.size() == 1);

	Vector<Pair<String, String>> keep_mappings;
	const Vector<String> keep_arguments = HaxeBuild::collect_arguments(false, false, Vector<HaxeBuild::Library>(), Vector<HaxeClassInfo>(), keep_mappings);
	CHECK(keep_arguments.has("--macro"));
	CHECK(keep_arguments.has("addGlobalMetadata('mylib.BaseThing', '@:keep', true, true, true)"));

	CHECK_FALSE(script->has_method("_ready"));
	CHECK(script->has_inherited_method("_ready"));
	CHECK(script->has_inherited_method("libraryMethod"));
	CHECK(script->has_inherited_method("ownMethod"));
	CHECK_FALSE(script->has_inherited_method("missingMethod"));
	List<MethodInfo> methods;
	script->get_inherited_script_method_list(&methods);
	HashSet<String> method_names;
	for (const MethodInfo &method : methods) {
		method_names.insert(method.name);
	}
	CHECK(method_names.has("_ready"));
	CHECK(method_names.has("libraryMethod"));
	CHECK(method_names.has("ownMethod"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a Haxe script keeps its Haxe parent chain alive") {
	const String dir = make_scratch_dir();
	const String source_dir = dir.path_join("source");
	const String parent_path = write_source(source_dir, "Parent.hx",
			"package;\n"
			"import godot.Node2D;\n"
			"class Parent extends Node2D {\n"
			"}\n");
	const String child_path = write_source(source_dir, "Child.hx",
			"package;\n"
			"import Parent;\n"
			"class Child extends Parent {\n"
			"}\n");
	SourceDirScope scope(source_dir);

	Ref<HaxeScript> child;
	child.instantiate();
	REQUIRE(child->load_source_code(child_path) == OK);
	REQUIRE(child->is_valid());

	Script *parent_ptr = nullptr;
	{
		Ref<Script> base = child->get_base_script();
		REQUIRE(base.is_valid());
		parent_ptr = base.ptr();
	}
	REQUIRE(parent_ptr != nullptr);
	Ref<Script> parent = child->get_base_script();
	CHECK(parent.ptr() == parent_ptr);
	CHECK(parent->get_path() == parent_path);

	CHECK(child->inherits_script(parent));
	CHECK(child->get_instance_base_type() == "Node2D");
	CHECK(parent->get_instance_base_type() == "Node2D");
	CHECK(parent->get_base_script().is_null());

	Ref<Resource> loaded = ResourceLoader::load(parent_path, "Script");
	CHECK(loaded.ptr() == parent.ptr());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] library @:globalClass types are registered with the editor") {
	const String dir = make_scratch_dir();
	const String haxelib_root = dir.path_join("haxelib");
	const String version_root = haxelib_root.path_join("visual").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json",
			"{\n\t\"name\": \"visual\",\n\t\"classPath\": \"src\"\n}\n");
	const String video_path = write_source(version_root.path_join("src").path_join("visual"), "Video.hx",
			"package visual;\n"
			"import godot.Sprite2D;\n"
			"@:globalClass\n"
			"class Video extends Sprite2D {\n"
			"\t@:exportFile([\"*.mp4\"])\n"
			"\t@:export var defaultVideo:String = \"\";\n"
			"}\n");
	(void)write_source(version_root.path_join("src").path_join("visual"), "Helper.hx",
			"package visual;\n"
			"class Helper {\n"
			"\tpublic static function ping():Void {}\n"
			"}\n");
	const String project_dir = dir.path_join("source");
	HaxelibDirScope lib_scope(haxelib_root);
	SourceDirScope src_scope(project_dir);

	const Vector<HaxeProject::LibraryGlobalClass> global_classes = HaxeProject::get_library_global_classes();
	REQUIRE(global_classes.size() == 1);
	CHECK(global_classes[0].name == "Video");
	CHECK(global_classes[0].native_base == "Sprite2D");
	const String registered_path = ProjectSettings::get_singleton()->localize_path(video_path);
	CHECK(global_classes[0].path == registered_path);

	const String project_thing_path = project_dir.path_join("ProjectThing.hx");
	ScriptServer::add_global_class("ProjectThing", "Node2D", "Haxe", project_thing_path, false, false);
	ScriptServer::add_global_class("GdThing", "Node2D", "GDScript", haxelib_root.path_join("GdThing.gd"), false, false);

	HaxeProject::sync_library_global_classes();
	CHECK(ScriptServer::is_global_class("Video"));
	CHECK(ScriptServer::get_global_class_language("Video") == "Haxe");
	CHECK(ScriptServer::get_global_class_native_base("Video") == "Sprite2D");
	CHECK(ScriptServer::get_global_class_path("Video") == registered_path);
	CHECK(ScriptServer::is_global_class("ProjectThing"));
	CHECK(ScriptServer::is_global_class("GdThing"));

	remove_scratch_dir(version_root);
	HaxeLibraryIndex::get_singleton()->invalidate();
	HaxeProject::invalidate();
	HaxeProject::sync_library_global_classes();
	CHECK_FALSE(ScriptServer::is_global_class("Video"));

	ScriptServer::remove_global_class("ProjectThing");
	ScriptServer::remove_global_class("GdThing");
	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] a library global class is packaged for an exported game") {
	const String dir = make_scratch_dir();
	const String haxelib_root = dir.path_join("haxelib");
	const String version_root = haxelib_root.path_join("visual").path_join("1.0.0");
	(void)write_source(version_root, "haxelib.json",
			"{\n\t\"name\": \"visual\",\n\t\"classPath\": \"src\"\n}\n");
	const String video_path = write_source(version_root.path_join("src").path_join("visual"), "Video.hx",
			"package visual;\n"
			"import godot.Sprite2D;\n"
			"@:globalClass\n"
			"class Video extends Sprite2D {\n"
			"\t@:export var defaultVideo:String = \"\";\n"
			"\toverride function _ready():Void {}\n"
			"}\n");
	const String project_dir = dir.path_join("source");
	HaxelibDirScope lib_scope(haxelib_root);
	SourceDirScope src_scope(project_dir);

	const String key = ProjectSettings::get_singleton()->localize_path(video_path);
	const String document = HaxeProject::serialize_script_metadata();
	{
		JSON json;
		REQUIRE(json.parse(document) == OK);
		Dictionary root = json.get_data();
		REQUIRE(root.has("scripts"));
		Dictionary scripts = root["scripts"];
		REQUIRE(scripts.has(key));
		Dictionary entry = scripts[key];
		CHECK(String(entry.get("name", String())) == "Video");
		CHECK(String(entry.get("base", String())) == "Sprite2D");
		CHECK(String(entry.get("fq_name", String())) == "visual.Video");
		CHECK((bool)entry.get("is_global_class", false));
		CHECK(String(entry.get("path", String())) == key);
	}

	(void)write_source(video_path.get_base_dir(), video_path.get_file(), "\n");
	const String manifest = dir.path_join("scripts.json");
	{
		Ref<FileAccess> file = FileAccess::open(manifest, FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string(document);
	}

	PackagedMetadataScope state;
	REQUIRE(HaxeProject::load_script_metadata(manifest));

	HaxeClassInfo info;
	REQUIRE(HaxeProject::get_class_info(key, info));
	CHECK(info.name == "Video");
	CHECK(info.fq_name == "visual.Video");
	CHECK(info.is_global_class);
	CHECK(HaxeProject::resolve_native_base(info) == "Sprite2D");

	Ref<HaxeScript> script;
	script.instantiate();
	REQUIRE(script->load_source_code(key) == OK);
	CHECK(script->is_valid());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] the Android NDK is found in every documented layout") {
	const String dir = make_scratch_dir();

	const auto make_ndk = [](const String &p_root, const String &p_name) {
		const String ndk = p_root.path_join(p_name);
		(void)write_source(ndk, "source.properties", "Pkg.Revision = 27.3.13750724\n");
		(void)write_source(ndk.path_join("toolchains/llvm/prebuilt"), ".keep", "");
		return ndk;
	};

	const String direct = make_ndk(dir.path_join("standalone"), "android-ndk-r29");
	CHECK(HaxeBuild::find_android_ndk(direct) == direct);

	const String versioned_root = dir.path_join("versioned");
	const String older = make_ndk(versioned_root, "25.2.9519653");
	const String newer = make_ndk(versioned_root, "27.3.13750724");
	CHECK(HaxeBuild::find_android_ndk(versioned_root) == newer);
	CHECK(HaxeBuild::find_android_ndk(older) == older);

	const String sdk = dir.path_join("android-sdk");
	const String sdk_ndk = make_ndk(sdk.path_join("ndk"), "27.3.13750724");
	CHECK(HaxeBuild::find_android_ndk(sdk) == sdk_ndk);

	const String legacy_sdk = dir.path_join("legacy-sdk");
	const String legacy_ndk = make_ndk(legacy_sdk, "ndk-bundle");
	CHECK(HaxeBuild::find_android_ndk(legacy_sdk) == legacy_ndk);

	CHECK(HaxeBuild::find_android_ndk(sdk.path_join("ndk")) == sdk_ndk);

	const String sibling_parent = dir.path_join("sibling");
	const String bare_sdk = sibling_parent.path_join("android-sdk");
	(void)write_source(bare_sdk.path_join("platform-tools"), "adb", "");
	const String sibling_ndk = make_ndk(sibling_parent, "android-ndk-r29");
	CHECK(HaxeBuild::find_android_ndk(bare_sdk) == sibling_ndk);

	CHECK(HaxeBuild::find_android_ndk(dir.path_join("missing").path_join("deep").path_join("ndk")).is_empty());
	CHECK(HaxeBuild::find_android_ndk(String()).is_empty());

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] an edited library changes the build signature") {
	const String dir = make_scratch_dir();
	const String class_path = dir.path_join("source");

	const String missing = HaxeBuild::library_edit_signature(class_path);
	CHECK_FALSE(missing.is_empty());

	(void)write_source(class_path, "Widget.hx", "class Widget {}\n");
	const String with_file = HaxeBuild::library_edit_signature(class_path);
	CHECK(with_file != missing);

	(void)write_source(class_path, "Widget.hx", "class Widget { var longer:String; }\n");
	const String edited = HaxeBuild::library_edit_signature(class_path);
	CHECK(edited != with_file);

	(void)write_source(class_path.path_join("pkg"), "Extra.hx", "package pkg;\nclass Extra {}\n");
	const String nested = HaxeBuild::library_edit_signature(class_path);
	CHECK(nested != edited);

	remove_scratch_dir(dir);
}

static void elf_put_u16(PackedByteArray &p_data, int64_t p_offset, uint16_t p_value) {
	p_data.write[p_offset] = p_value & 0xff;
	p_data.write[p_offset + 1] = (p_value >> 8) & 0xff;
}

static void elf_put_u32(PackedByteArray &p_data, int64_t p_offset, uint32_t p_value) {
	for (int i = 0; i < 4; i++) {
		p_data.write[p_offset + i] = (p_value >> (8 * i)) & 0xff;
	}
}

static void elf_put_u64(PackedByteArray &p_data, int64_t p_offset, uint64_t p_value) {
	for (int i = 0; i < 8; i++) {
		p_data.write[p_offset + i] = (p_value >> (8 * i)) & 0xff;
	}
}

static PackedByteArray build_test_elf(const String &p_soname, const Vector<String> &p_needed, uint16_t p_machine) {
	PackedByteArray strings;
	Vector<uint64_t> needed_offsets;
	auto add_string = [&strings](const String &p_value) -> uint64_t {
		const uint64_t offset = strings.size();
		for (int i = 0; i < p_value.length(); i++) {
			strings.push_back((uint8_t)p_value[i]);
		}
		strings.push_back(0);
		return offset;
	};
	const uint64_t soname_offset = add_string(p_soname);
	for (const String &needed : p_needed) {
		needed_offsets.push_back(add_string(needed));
	}

	const int64_t dynamic_offset = 0x100;
	const int64_t string_offset = 0x200;
	const uint64_t load_base = 0x1000;
	const int entries = p_needed.size() + 4;
	const int64_t dynamic_size = (int64_t)entries * 16;
	const int64_t total_size = string_offset + strings.size();

	PackedByteArray data;
	data.resize(total_size);
	data.fill(0);

	data.write[0] = 0x7f;
	data.write[1] = 'E';
	data.write[2] = 'L';
	data.write[3] = 'F';
	data.write[4] = 2;
	data.write[5] = 1;
	data.write[6] = 1;
	elf_put_u16(data, 16, 3);
	elf_put_u16(data, 18, p_machine);
	elf_put_u32(data, 20, 1);
	elf_put_u64(data, 32, 0x40);
	elf_put_u16(data, 52, 64);
	elf_put_u16(data, 54, 56);
	elf_put_u16(data, 56, 2);

	const int64_t load_header = 0x40;
	elf_put_u32(data, load_header + 0, 1);
	elf_put_u64(data, load_header + 8, 0);
	elf_put_u64(data, load_header + 16, load_base);
	elf_put_u64(data, load_header + 24, load_base);
	elf_put_u64(data, load_header + 32, total_size);
	elf_put_u64(data, load_header + 40, total_size);
	elf_put_u64(data, load_header + 48, 0x1000);

	const int64_t dynamic_header = load_header + 56;
	elf_put_u32(data, dynamic_header + 0, 2);
	elf_put_u64(data, dynamic_header + 8, dynamic_offset);
	elf_put_u64(data, dynamic_header + 16, load_base + dynamic_offset);
	elf_put_u64(data, dynamic_header + 24, load_base + dynamic_offset);
	elf_put_u64(data, dynamic_header + 32, dynamic_size);
	elf_put_u64(data, dynamic_header + 40, dynamic_size);
	elf_put_u64(data, dynamic_header + 48, 8);

	int64_t entry = dynamic_offset;
	auto put_entry = [&data, &entry](uint64_t p_tag, uint64_t p_value) {
		elf_put_u64(data, entry, p_tag);
		elf_put_u64(data, entry + 8, p_value);
		entry += 16;
	};
	for (const uint64_t needed_offset : needed_offsets) {
		put_entry(1, needed_offset);
	}
	put_entry(14, soname_offset);
	put_entry(5, load_base + string_offset);
	put_entry(10, strings.size());
	put_entry(0, 0);

	for (int i = 0; i < strings.size(); i++) {
		data.write[string_offset + i] = strings[i];
	}
	return data;
}

static Error write_bytes(const String &p_path, const PackedByteArray &p_data) {
	DirAccess::make_dir_recursive_absolute(p_path.get_base_dir());
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	if (file.is_null()) {
		return ERR_CANT_CREATE;
	}
	file->store_buffer(p_data);
	return OK;
}

TEST_CASE("[Modules][Haxe] the ELF reader reports soname and dynamic dependencies") {
	const String dir = make_scratch_dir();

	Vector<String> needed;
	needed.push_back("libvlc.so");
	needed.push_back("libc++_shared.so");
	const String path = dir.path_join("libsample.so");
	REQUIRE(write_bytes(path, build_test_elf("libsample.so", needed, HaxeElf::MACHINE_AARCH64)) == OK);

	HaxeElf::Object object;
	REQUIRE(HaxeElf::parse(path, object) == OK);
	CHECK(object.bits == 64);
	CHECK(object.machine == HaxeElf::MACHINE_AARCH64);
	CHECK(object.soname == "libsample.so");
	REQUIRE(object.needed.size() == 2);
	CHECK(object.needed[0] == "libvlc.so");
	CHECK(object.needed[1] == "libc++_shared.so");

	CHECK(HaxeElf::abi_to_machine("arm64-v8a") == HaxeElf::MACHINE_AARCH64);
	CHECK(HaxeElf::abi_to_machine("armeabi-v7a") == HaxeElf::MACHINE_ARM);
	CHECK(HaxeElf::abi_to_machine("x86") == HaxeElf::MACHINE_X86);
	CHECK(HaxeElf::abi_to_machine("x86_64") == HaxeElf::MACHINE_X86_64);
	CHECK(HaxeElf::abi_to_machine("wasm32") == HaxeElf::MACHINE_NONE);
	CHECK(HaxeElf::machine_to_abi(HaxeElf::MACHINE_X86_64) == "x86_64");

	const String text = write_source(dir, "not_elf.so", "not an ELF object\n");
	CHECK(HaxeElf::parse(text, object) != OK);

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] bundled native libraries are resolved for one Android ABI") {
	const String dir = make_scratch_dir();
	const String haxelib = dir.path_join("haxelib");
	const String libdir = haxelib.path_join("hxvlc-godot").path_join("git").path_join("lib");

	Vector<String> root_needed;
	root_needed.push_back("libvlc.so");
	root_needed.push_back("libm.so");
	const String root_path = dir.path_join("libmy_project.so");
	REQUIRE(write_bytes(root_path, build_test_elf("libmy_project.so", root_needed, HaxeElf::MACHINE_AARCH64)) == OK);

	Vector<String> vlc_needed;
	vlc_needed.push_back("libc++_shared.so");
	Vector<String> none;
	REQUIRE(write_bytes(libdir.path_join("libvlc-64.so"),
					build_test_elf("libvlc.so", vlc_needed, HaxeElf::MACHINE_AARCH64)) == OK);
	REQUIRE(write_bytes(libdir.path_join("libvlc-v7.so"),
					build_test_elf("libvlc.so", vlc_needed, HaxeElf::MACHINE_ARM)) == OK);
	REQUIRE(write_bytes(libdir.path_join("libc++_shared-64.so"),
					build_test_elf("libc++_shared.so", none, HaxeElf::MACHINE_AARCH64)) == OK);

	HaxelibDirScope lib_scope(haxelib);

	const Vector<HaxeProject::NativeLibrary> arm64 = HaxeProject::resolve_native_libraries(root_path, "arm64-v8a");
	REQUIRE(arm64.size() == 2);
	HashSet<String> names;
	for (const HaxeProject::NativeLibrary &library : arm64) {
		names.insert(library.name);
	}
	CHECK(names.has("libvlc.so"));
	CHECK(names.has("libc++_shared.so"));
	for (const HaxeProject::NativeLibrary &library : arm64) {
		CHECK(library.path.get_file().ends_with("-64.so"));
	}

	Vector<String> missing;
	const Vector<HaxeProject::NativeLibrary> armv7 = HaxeProject::resolve_native_libraries(root_path, "armeabi-v7a", &missing);
	REQUIRE(armv7.size() == 1);
	CHECK(armv7[0].name == "libvlc.so");
	CHECK(armv7[0].path.get_file() == "libvlc-v7.so");
	CHECK(missing.has("libm.so"));
	CHECK(missing.has("libc++_shared.so"));

	remove_scratch_dir(dir);
}

TEST_CASE("[Modules][Haxe] HaxeAudioStream is written by a producer thread and pulled by the mixer") {
	Ref<HaxeAudioStream> stream;
	stream.instantiate();
	CHECK(stream->get_stream_name() == "HaxeAudioStream");
	CHECK(stream->is_monophonic());
	CHECK(stream->buffered_frames() == 0);

	const double rate = 44100.0;
	stream->configure(rate, 0.5, 0.04);
	const int target = (int)Math::ceil(rate * 0.04);

	LocalVector<int16_t> samples;
	const int16_t raw = 16384;
	const auto write_mono = [&](int p_count) {
		samples.resize(p_count);
		for (int i = 0; i < p_count; i++) {
			samples[i] = raw;
		}
		return stream->write_frames(samples.ptr(), p_count, 1);
	};

	CHECK(write_mono(100) == 100);
	CHECK(stream->buffered_frames() == 100);

	LocalVector<AudioFrame> mixed;
	mixed.resize(512);

	Ref<AudioStreamPlayback> playback = stream->instantiate_playback();
	REQUIRE(playback.is_valid());
	CHECK(!playback->is_playing());
	playback->start(0.0);
	CHECK(playback->is_playing());

	CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	for (int i = 0; i < 512; i++) {
		CHECK(mixed[i].left == 0.0f);
		CHECK(mixed[i].right == 0.0f);
	}
	CHECK(stream->buffered_frames() == 100);

	CHECK(write_mono(target) == target);
	CHECK(stream->buffered_frames() == 100 + target);

	CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	bool heard = false;
	for (int i = 0; i < 512; i++) {
		CHECK(mixed[i].left == mixed[i].right);
		if (Math::abs(mixed[i].left) > 0.01f) {
			heard = true;
		}
	}
	CHECK(heard);
	CHECK(stream->buffered_frames() < 100 + target);
	CHECK(stream->get_underrun_count() == 0);

	while (stream->buffered_frames() > 0) {
		CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	}
	CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	CHECK(stream->get_underrun_count() > 0);

	stream->reset_queue();
	CHECK(stream->buffered_frames() == 0);
	CHECK(write_mono(200) == 200);
	CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	CHECK(stream->buffered_frames() == 200);

	CHECK(write_mono(30000) == 30000);
	CHECK(stream->buffered_frames() == 30200);
	CHECK(stream->pull_frames(mixed.ptr(), 512) == 512);
	CHECK(stream->get_trimmed_frames() > 0);
	CHECK(stream->buffered_frames() <= target);

	stream->reset_queue();
	const int taken = write_mono(200000);
	CHECK(taken > 0);
	CHECK((int64_t)taken == stream->buffered_frames());
	CHECK(stream->get_dropped_frames() == 200000 - taken);

	playback->stop();
	CHECK(!playback->is_playing());
	CHECK(playback->get_playback_position() >= 0.0);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Modules][Haxe] a Haxe function converts to a Callable implicitly") {
	if (!HaxeSupport::is_available()) {
		return;
	}
	const String dir = HaxeSupport::get_dir();
	REQUIRE_FALSE(dir.is_empty());

	Ref<FileAccess> file = FileAccess::open(dir.path_join("std").path_join("godot").path_join("Callable.hx"), FileAccess::READ);
	REQUIRE(file.is_valid());
	const String source = file->get_as_utf8_string();
	CHECK(source.find("class CallableImpl {") >= 0);
	CHECK(source.find("abstract Callable(CallableImpl) {") >= 0);
	CHECK(source.find("@:forwardStatics") >= 0);
	CHECK(source.find("fromHaxeFunction1(fn:(Dynamic)->Void)") >= 0);
	CHECK(source.find("fromHaxeAsyncFunction0(fn:Void->hxgodot.Future<Dynamic>)") >= 0);
	CHECK(source.find("hxgodot.Coroutine.bridge") >= 0);

	Ref<FileAccess> glue_file = FileAccess::open(dir.path_join("toolchain").path_join("glue.cpp"), FileAccess::READ);
	REQUIRE(glue_file.is_valid());
	CHECK(glue_file->get_as_utf8_string().find("\"godot.CallableImpl\"") >= 0);
}

TEST_CASE("[Modules][Haxe] Haxe warnings are parsed separately from errors") {
	HaxeBuild::Result result;
	HaxeBuild::parse_diagnostics(
			"source/Demo.hx:10: characters 11-39 : Warning : await a timer.timeout\n"
			"source/Demo.hx:12: characters 3-9 : Unknown identifier : foo\n",
			Vector<Pair<String, String>>(), result);
	REQUIRE(result.errors.size() == 1);
	REQUIRE(result.warnings.size() == 1);
	CHECK(result.warnings[0].line == 10);
	CHECK(result.warnings[0].message == "await a timer.timeout");
	CHECK(result.errors[0].line == 12);
	CHECK(result.errors[0].message == "Unknown identifier : foo");
}

TEST_CASE("[Modules][Haxe] the debugger mirrors AssetLibrary registrations into the editor") {
	Array register_data;
	register_data.push_back("editor_media");
	Array paths;
	paths.push_back("/tmp/hxgodot_editor_media_one");
	paths.push_back("/tmp/hxgodot_editor_media_two");
	register_data.push_back(paths);
	register_data.push_back(false);
	register_data.push_back(true);
	CHECK(HaxeAssetLibraryDebuggerPlugin::apply_capture("asset_library:register", register_data));

	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);
	CHECK(library->has_path("editor_media"));
	CHECK_EQ(library->get_base_paths("editor_media").size(), 2);

	Array unregister_data;
	unregister_data.push_back("editor_media");
	CHECK(HaxeAssetLibraryDebuggerPlugin::apply_capture("asset_library:unregister", unregister_data));
	CHECK_FALSE(library->has_path("editor_media"));
}
#endif

} //namespace TestHaxe
