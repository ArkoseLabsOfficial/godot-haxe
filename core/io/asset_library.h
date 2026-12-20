/**************************************************************************/
/*  asset_library.h                                                       */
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

#include "core/io/image.h"
#include "core/io/resource.h"
#include "core/io/resource_loader.h"
#include "core/object/object.h"
#include "core/os/mutex.h"
#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/variant/variant.h"

class AssetLibrary : public Object {
	GDCLASS(AssetLibrary, Object);

public:
	typedef Ref<Resource> (*ImportHandler)(const String &p_absolute_path, const Ref<Image> &p_image, const String &p_extension);

	static bool is_image_extension(const String &p_extension);
	static bool is_font_extension(const String &p_extension);

private:
	struct ImportJob {
		String source;
		String absolute;
		bool image = false;
		bool font = false;
		Ref<Image> image_data;
		Ref<Resource> resource;
		String error;
		bool failed = false;
	};

	static AssetLibrary *singleton;
	static ImportHandler import_handler;

	mutable Mutex import_mutex;
	HashMap<String, Ref<Resource>> cache;
	HashSet<String> importing;
	HashMap<int, ImportJob> jobs;
	int next_job_id = 1;
	int pending_imports = 0;

	String cache_directory = "user://asset_library";

	String _cache_key(const String &p_source) const;
	String _cache_dir_absolute() const;
	String _record_path(const String &p_key) const;
	String _artifact_path(const String &p_key) const;
	bool _record_matches(const String &p_key, const String &p_absolute, const String &p_source) const;
	void _write_record(const String &p_key, const String &p_source, const String &p_absolute) const;
	Ref<Resource> _load_artifact(const String &p_key) const;
	Error _save_artifact(const String &p_key, const Ref<Resource> &p_resource) const;
	Ref<Resource> _build_resource(const String &p_absolute, const Ref<Image> &p_image, const String &p_extension) const;
	Ref<Resource> _import_sync(const String &p_source, const String &p_absolute);
	void _forget_prefix(const String &p_name);

	void _notify_debugger_registered(const String &p_name, bool p_writable, bool p_import) const;
	void _notify_debugger_unregistered(const String &p_name) const;

	void _run_import_task(int p_job_id);
	void _finish_import_task(int p_job_id);

protected:
	static void _bind_methods();

public:
	static AssetLibrary *get_singleton();
	static void set_import_handler(ImportHandler p_handler);

	static bool is_asset_path(const String &p_path);

	Error register_path(const String &p_name, const String &p_base_path, bool p_writable = false, bool p_import = true);
	Error register_paths(const String &p_name, const Vector<String> &p_base_paths, bool p_writable = false, bool p_import = true);
	bool unregister_path(const String &p_name);
	bool has_path(const String &p_name) const;
	String get_path(const String &p_name) const;
	Vector<String> get_base_paths(const String &p_name) const;
	Vector<String> get_paths() const;

	String resolve_path(const String &p_path) const;
	String localize_path(const String &p_absolute_path) const;
	bool exists(const String &p_path) const;

	PackedByteArray get_bytes(const String &p_path) const;
	String get_text(const String &p_path) const;

	Ref<Resource> load(const String &p_path, const String &p_type_hint = String());
	Ref<Resource> get_cached(const String &p_path) const;
	Error import_async(const String &p_path);
	Error import_directory_async(const String &p_path);
	bool is_importing(const String &p_path) const;
	int get_pending_imports() const;
	void clear_cache();

	void set_cache_directory(const String &p_path);
	String get_cache_directory() const;

	AssetLibrary();
	~AssetLibrary();
};

class ResourceFormatLoaderAssetLibrary : public ResourceFormatLoader {
public:
	virtual Ref<Resource> load(const String &p_path, const String &p_original_path = "", Error *r_error = nullptr, bool p_use_sub_threads = false, float *r_progress = nullptr, CacheMode p_cache_mode = CACHE_MODE_REUSE) override;
	virtual void get_recognized_extensions(List<String> *p_extensions) const override;
	virtual bool recognize_path(const String &p_path, const String &p_for_type = String()) const override;
	virtual bool exists(const String &p_path) const override;
	virtual bool handles_type(const String &p_type) const override;
	virtual String get_resource_type(const String &p_path) const override;
};
