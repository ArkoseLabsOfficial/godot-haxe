/**************************************************************************/
/*  test_asset_library.cpp                                                */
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

#include "core/config/project_settings.h"
#include "core/io/asset_library.h"
#include "core/io/asset_path_registry.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/image.h"
#include "core/io/resource_loader.h"
#include "core/os/os.h"
#include "scene/2d/sprite_2d.h"
#include "scene/gui/file_dialog.h"
#include "scene/resources/packed_scene.h"
#include "tests/test_macros.h"

TEST_FORCE_LINK(test_asset_library)

namespace TestAssetLibrary {

static String make_scratch_dir() {
	const String directory = OS::get_singleton()->get_temp_path().path_join("godot_asset_library_test");
	DirAccess::make_dir_recursive_absolute(directory);
	return directory;
}

TEST_CASE("[AssetLibrary] Path registration and traversal") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	const String base = make_scratch_dir();
	REQUIRE_EQ(library->register_path("testmedia", base), OK);
	CHECK(library->has_path("testmedia"));
	CHECK_EQ(library->get_path("testmedia"), base.simplify_path());
	CHECK(library->get_paths().has("testmedia"));
	CHECK_EQ(library->resolve_path("testmedia://a/b.txt"), base.simplify_path().path_join("a/b.txt"));

	CHECK(library->resolve_path("testmedia://../escape.txt").is_empty());
	CHECK(library->resolve_path("testmedia:///etc/passwd").is_empty());

	CHECK_EQ(library->localize_path(base.path_join("a/b.txt")), "testmedia://a/b.txt");

	CHECK(library->unregister_path("testmedia"));
	CHECK_FALSE(library->has_path("testmedia"));
}

TEST_CASE("[AssetLibrary] Reserved names are refused") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	CHECK_EQ(library->register_path("res", make_scratch_dir()), ERR_INVALID_PARAMETER);
	CHECK_EQ(library->register_path("user", make_scratch_dir()), ERR_INVALID_PARAMETER);
	CHECK_EQ(library->register_path("bad name", make_scratch_dir()), ERR_INVALID_PARAMETER);
}

TEST_CASE("[AssetLibrary] res:// and user:// roots stay virtual") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	REQUIRE_EQ(library->register_path("testres", "res://assets"), OK);
	CHECK_EQ(library->get_path("testres"), "res://assets");
	CHECK_EQ(library->resolve_path("testres://a/b.txt"), "res://assets/a/b.txt");
	CHECK_EQ(library->localize_path("res://assets/a/b.txt"), "testres://a/b.txt");
	CHECK_EQ(library->localize_path("res://assets"), "testres://");

	REQUIRE_EQ(library->register_path("testroot", "res://"), OK);
	CHECK_EQ(library->get_path("testroot"), "res://");
	CHECK_EQ(library->resolve_path("testroot://a.txt"), "res://a.txt");
	CHECK(library->resolve_path("testroot://../escape.txt").is_empty());

	CHECK_EQ(AssetPathRegistry::to_asset_path("res://assets/a/b.txt", "testres"), "testres://a/b.txt");
	CHECK_EQ(AssetPathRegistry::to_asset_path("res://a.txt", "testroot"), "testroot://a.txt");
	CHECK_EQ(AssetPathRegistry::to_asset_path("res://myImage.png", "myWritedThing"), "myWritedThing://myImage.png");
	CHECK_EQ(AssetPathRegistry::to_asset_path("user://data/image.png", "myWritedThing"), "myWritedThing://data/image.png");
	CHECK(AssetPathRegistry::is_reserved_name("res"));
	CHECK_FALSE(AssetPathRegistry::is_reserved_name("myWritedThing"));

	REQUIRE_EQ(library->register_path("testrelative", "assets"), OK);
	CHECK_EQ(library->get_path("testrelative"), "res://assets");

	const String user_root = "user://asset_library_test";
	OS::get_singleton()->ensure_user_data_dir();
	DirAccess::make_dir_recursive_absolute(user_root);
	const String mixed_name = "mixed_asset_library_test.txt";
	{
		Ref<FileAccess> file = FileAccess::open(user_root.path_join(mixed_name), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("from user");
	}
	Vector<String> mixed;
	mixed.push_back("res://assets");
	mixed.push_back(user_root);
	REQUIRE_EQ(library->register_paths("testmixed", mixed, false, false), OK);
	CHECK_EQ(library->get_path("testmixed"), "res://assets");
	CHECK_EQ(library->get_base_paths("testmixed")[1], user_root);
	CHECK_EQ(library->resolve_path("testmixed://" + mixed_name), user_root.path_join(mixed_name));
	CHECK_EQ(library->get_text("testmixed://" + mixed_name), "from user");
	CHECK_EQ(library->localize_path(user_root.path_join(mixed_name)), "testmixed://" + mixed_name);

	CHECK_EQ(library->register_path("testuser", user_root, true), OK);
	CHECK_EQ(library->get_path("testuser"), user_root);
	{
		Ref<FileAccess> file = FileAccess::open("testuser://hello.txt", FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("user data");
	}
	CHECK_EQ(library->get_text("testuser://hello.txt"), "user data");

	Ref<Image> image = Image::create_empty(2, 2, false, Image::FORMAT_RGBA8);
	REQUIRE(image.is_valid());
	REQUIRE_EQ(image->save_png("testuser://dot.png"), OK);
	REQUIRE(library->load("testuser://dot.png").is_valid());
	CHECK(library->get_cached("testuser://dot.png").is_valid());
	REQUIRE_EQ(library->register_path("testuser", user_root.path_join("other"), true), OK);
	CHECK(library->get_cached("testuser://dot.png").is_null());

	library->unregister_path("testres");
	library->unregister_path("testroot");
	library->unregister_path("testrelative");
	library->unregister_path("testmixed");
	library->unregister_path("testuser");
	DirAccess::remove_absolute(user_root.path_join("hello.txt"));
	DirAccess::remove_absolute(user_root.path_join("dot.png"));
	DirAccess::remove_absolute(user_root.path_join(mixed_name));
	DirAccess::remove_absolute(user_root.path_join("other"));
	DirAccess::remove_absolute(user_root);
}

TEST_CASE("[AssetLibrary] Runtime preview folder and prefix localization") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);
	REQUIRE_FALSE(AssetPathRegistry::is_editor_mode());

	const String name = "testruntimepreview";
	const String preview_dir = "res://directories/" + name;
	const bool parent_existed = DirAccess::dir_exists_absolute("res://directories");
	DirAccess::make_dir_recursive_absolute(preview_dir);
	{
		Ref<FileAccess> file = FileAccess::open(preview_dir.path_join("preview.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("preview-folder");
	}

	const String base = make_scratch_dir().path_join("runtime_preview_base");
	DirAccess::make_dir_recursive_absolute(base);
	{
		Ref<FileAccess> file = FileAccess::open(base.path_join("preview.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("runtime-base");
	}
	{
		Ref<FileAccess> file = FileAccess::open(base.path_join("runtime_only.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("runtime-only");
	}

	REQUIRE_EQ(library->register_path(name, base), OK);
	CHECK_EQ(AssetPathRegistry::resolve(name + "://preview.txt"), preview_dir.path_join("preview.txt"));
	CHECK_EQ(library->resolve_path(name + "://preview.txt"), preview_dir.path_join("preview.txt"));
	CHECK_EQ(library->get_text(name + "://preview.txt"), "preview-folder");
	CHECK_EQ(library->get_text(name + "://runtime_only.txt"), "runtime-only");
	CHECK_EQ(library->localize_path(preview_dir.path_join("preview.txt")), name + "://preview.txt");
	CHECK_EQ(library->resolve_path(preview_dir.path_join("preview.txt")), name + "://preview.txt");

	library->unregister_path(name);
	DirAccess::remove_absolute(preview_dir.path_join("preview.txt"));
	DirAccess::remove_absolute(preview_dir);
	if (!parent_existed) {
		DirAccess::remove_absolute("res://directories");
	}
	DirAccess::remove_absolute(base.path_join("preview.txt"));
	DirAccess::remove_absolute(base.path_join("runtime_only.txt"));
	DirAccess::remove_absolute(base);
}

#ifdef TOOLS_ENABLED
TEST_CASE("[Editor][AssetLibrary] Editor preview folder and safe path reporting") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);
	REQUIRE(AssetPathRegistry::is_editor_mode());

	const String name = "testeditorpreview";
	const String only_name = "testonlypreview";
	const String preview_dir = "res://directories/" + name;
	const String only_preview_dir = "res://directories/" + only_name;
	const bool parent_existed = DirAccess::dir_exists_absolute("res://directories");
	DirAccess::make_dir_recursive_absolute(preview_dir);
	DirAccess::make_dir_recursive_absolute(only_preview_dir);
	{
		Ref<FileAccess> file = FileAccess::open(preview_dir.path_join("preview.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("editor-preview");
	}
	{
		Ref<FileAccess> file = FileAccess::open(only_preview_dir.path_join("only.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("only-preview");
	}
	Ref<Image> image = Image::create_empty(2, 2, false, Image::FORMAT_RGBA8);
	REQUIRE(image.is_valid());
	REQUIRE_EQ(image->save_png(preview_dir.path_join("dot.png")), OK);
	{
		Ref<FileAccess> scene_file = FileAccess::open(preview_dir.path_join("preview_scene.tscn"), FileAccess::WRITE);
		REQUIRE(scene_file.is_valid());
		scene_file->store_string("[gd_scene format=3]\n\n[node name=\"Root\" type=\"Node\"]\n");
	}

	const String base = make_scratch_dir().path_join("editor_preview_base");
	DirAccess::make_dir_recursive_absolute(base);
	{
		Ref<FileAccess> file = FileAccess::open(base.path_join("preview.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("runtime-base");
	}
	REQUIRE_EQ(library->register_path(name, base), OK);

	CHECK_EQ(AssetPathRegistry::resolve(name + "://preview.txt"), preview_dir.path_join("preview.txt"));
	CHECK_EQ(FileAccess::get_file_as_string(name + "://preview.txt"), "editor-preview");
	CHECK_EQ(library->get_text(name + "://preview.txt"), "editor-preview");
	Ref<Resource> loaded = library->load(name + "://dot.png");
	REQUIRE(loaded.is_valid());
	CHECK(loaded->is_class("ImageTexture"));
	Ref<Resource> scene = ResourceLoader::load(name + "://preview_scene.tscn");
	REQUIRE(scene.is_valid());
	CHECK(scene->is_class("PackedScene"));

	CHECK_EQ(library->resolve_path(name + "://preview.txt"), name + "://preview.txt");
	CHECK_EQ(library->localize_path(preview_dir.path_join("preview.txt")), name + "://preview.txt");
	CHECK_EQ(library->localize_path(ProjectSettings::get_singleton()->globalize_path(preview_dir.path_join("preview.txt"))), name + "://preview.txt");
	CHECK_EQ(library->resolve_path(preview_dir.path_join("preview.txt")), name + "://preview.txt");

	CHECK(AssetPathRegistry::is_asset_path(only_name + "://only.txt"));
	CHECK_EQ(AssetPathRegistry::resolve(only_name + "://only.txt"), only_preview_dir.path_join("only.txt"));
	CHECK_EQ(library->get_text(only_name + "://only.txt"), "only-preview");

	FileDialog *dialog = memnew(FileDialog);
	dialog->set_file_mode(FileDialog::FILE_MODE_OPEN_FILE);
	dialog->set_current_path(preview_dir.path_join("preview.txt"));
	CHECK_EQ(dialog->get_current_path(), name + "://preview.txt");
	dialog->set_current_path(name + "://preview.txt");
	CHECK_EQ(dialog->get_current_path(), name + "://preview.txt");
	memdelete(dialog);

	library->clear_cache();
	library->unregister_path(name);
	DirAccess::remove_absolute(preview_dir.path_join("preview.txt"));
	DirAccess::remove_absolute(preview_dir.path_join("dot.png"));
	DirAccess::remove_absolute(preview_dir.path_join("preview_scene.tscn"));
	DirAccess::remove_absolute(preview_dir);
	DirAccess::remove_absolute(only_preview_dir.path_join("only.txt"));
	DirAccess::remove_absolute(only_preview_dir);
	if (!parent_existed) {
		DirAccess::remove_absolute("res://directories");
	}
	DirAccess::remove_absolute(base.path_join("preview.txt"));
	DirAccess::remove_absolute(base);
}
#endif

TEST_CASE("[AssetLibrary] Multiple roots are searched in order") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	const String base = make_scratch_dir();
	const String root_a = base.path_join("root_a");
	const String root_b = base.path_join("root_b");
	DirAccess::make_dir_recursive_absolute(root_a);
	DirAccess::make_dir_recursive_absolute(root_b);

	{
		Ref<FileAccess> file = FileAccess::open(root_a.path_join("both.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("from root_a");
	}
	{
		Ref<FileAccess> file = FileAccess::open(root_b.path_join("both.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("from root_b");
	}
	{
		Ref<FileAccess> file = FileAccess::open(root_b.path_join("only_b.txt"), FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("only in root_b");
	}

	Vector<String> roots;
	roots.push_back(root_a);
	roots.push_back(root_b);
	REQUIRE_EQ(library->register_paths("testmedia", roots), OK);

	CHECK_EQ(library->get_path("testmedia"), root_a.simplify_path());
	Vector<String> stored = library->get_base_paths("testmedia");
	REQUIRE_EQ(stored.size(), 2);
	CHECK_EQ(stored[0], root_a.simplify_path());
	CHECK_EQ(stored[1], root_b.simplify_path());

	CHECK_EQ(library->resolve_path("testmedia://both.txt"), root_a.simplify_path().path_join("both.txt"));
	CHECK_EQ(library->get_text("testmedia://both.txt"), "from root_a");
	CHECK_EQ(library->resolve_path("testmedia://only_b.txt"), root_b.simplify_path().path_join("only_b.txt"));
	CHECK_EQ(library->get_text("testmedia://only_b.txt"), "only in root_b");

	REQUIRE_EQ(library->register_paths("testmedia", roots, true), OK);
	{
		Ref<FileAccess> file = FileAccess::open("testmedia://new.txt", FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("written");
	}
	CHECK(FileAccess::exists(root_a.path_join("new.txt")));

	CHECK_EQ(library->register_paths("testmedia", Vector<String>()), ERR_INVALID_PARAMETER);

	library->unregister_path("testmedia");
}

TEST_CASE("[AssetLibrary] FileAccess and DirAccess") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	const String base = make_scratch_dir();
	REQUIRE_EQ(library->register_path("testmedia", base, true), OK);

	{
		Ref<FileAccess> file = FileAccess::open("testmedia://hello.txt", FileAccess::WRITE);
		REQUIRE(file.is_valid());
		file->store_string("hello from the asset library");
	}

	CHECK(library->exists("testmedia://hello.txt"));
	CHECK_EQ(library->get_text("testmedia://hello.txt"), "hello from the asset library");
	CHECK_EQ(library->get_bytes("testmedia://hello.txt").size(), 28);

	{
		Ref<FileAccess> file = FileAccess::open("testmedia://hello.txt", FileAccess::READ);
		REQUIRE(file.is_valid());
		CHECK_EQ(file->get_as_text(), "hello from the asset library");
	}

	{
		Ref<DirAccess> directory = DirAccess::open("testmedia://");
		REQUIRE(directory.is_valid());
		CHECK(directory->get_files().has("hello.txt"));
	}

	library->unregister_path("testmedia");
}

TEST_CASE("[AssetLibrary] Runtime import and scene loading") {
	AssetLibrary *library = AssetLibrary::get_singleton();
	REQUIRE(library != nullptr);

	const String base = make_scratch_dir();
	REQUIRE_EQ(library->register_path("testmedia", base, true), OK);

	Ref<Image> image = Image::create_empty(2, 2, false, Image::FORMAT_RGBA8);
	REQUIRE(image.is_valid());
	image->fill(Color(1, 0, 0));
	REQUIRE_EQ(image->save_png("testmedia://dot.png"), OK);

	Ref<Resource> imported = library->load("testmedia://dot.png");
	REQUIRE(imported.is_valid());
	CHECK(imported->is_class("ImageTexture"));

	CHECK(library->get_cached("testmedia://dot.png").is_valid());
	CHECK(library->get_cached("testmedia://nothing.png").is_null());

	Ref<Resource> loaded = ResourceLoader::load("testmedia://dot.png");
	REQUIRE(loaded.is_valid());
	CHECK(loaded->is_class("ImageTexture"));

	{
		Ref<FileAccess> scene_file = FileAccess::open("testmedia://sprite.tscn", FileAccess::WRITE);
		REQUIRE(scene_file.is_valid());
		scene_file->store_string(
				"[gd_scene load_steps=2 format=3]\n\n"
				"[ext_resource type=\"Texture2D\" path=\"testmedia://dot.png\" id=\"1_tex\"]\n\n"
				"[node name=\"Root\" type=\"Sprite2D\"]\n"
				"texture = ExtResource(\"1_tex\")\n");
	}

	Ref<Resource> scene_resource = ResourceLoader::load("testmedia://sprite.tscn");
	REQUIRE(scene_resource.is_valid());
	REQUIRE(scene_resource->is_class("PackedScene"));

	Ref<PackedScene> packed = scene_resource;
	Node *node = packed->instantiate();
	REQUIRE(node != nullptr);
	Sprite2D *sprite = Object::cast_to<Sprite2D>(node);
	REQUIRE(sprite != nullptr);
	REQUIRE(sprite->get_texture().is_valid());
	CHECK(sprite->get_texture()->is_class("ImageTexture"));
	memdelete(sprite);

	{
		Ref<DirAccess> cache = DirAccess::open(library->get_cache_directory());
		REQUIRE(cache.is_valid());
		bool has_record = false;
		for (const String &file : cache->get_files()) {
			if (file.ends_with(".import")) {
				has_record = true;
			}
		}
		CHECK(has_record);
	}
	CHECK(library->get_pending_imports() == 0);

	library->clear_cache();
	library->unregister_path("testmedia");
}

} // namespace TestAssetLibrary
