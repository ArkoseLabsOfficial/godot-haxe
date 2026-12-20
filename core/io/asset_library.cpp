/**************************************************************************/
/*  asset_library.cpp                                                     */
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

#include "asset_library.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/debugger/engine_debugger.h"
#include "core/io/asset_path_registry.h"
#include "core/io/config_file.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_saver.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/message_queue.h"
#include "core/object/worker_thread_pool.h"

AssetLibrary *AssetLibrary::singleton = nullptr;
AssetLibrary::ImportHandler AssetLibrary::import_handler = nullptr;

static const char *const _image_extensions[] = {
	"png", "jpg", "jpeg", "webp", "bmp", "tga", "svg", "ktx", "dds", "exr", "hdr"
};

static const char *const _font_extensions[] = {
	"ttf", "otf", "woff", "woff2"
};

AssetLibrary::AssetLibrary() {
	singleton = this;
}

AssetLibrary::~AssetLibrary() {
	if (singleton == this) {
		singleton = nullptr;
	}
}

AssetLibrary *AssetLibrary::get_singleton() {
	return singleton;
}

void AssetLibrary::set_import_handler(ImportHandler p_handler) {
	import_handler = p_handler;
}

bool AssetLibrary::is_image_extension(const String &p_extension) {
	for (const char *extension : _image_extensions) {
		if (p_extension == extension) {
			return true;
		}
	}
	return false;
}

bool AssetLibrary::is_font_extension(const String &p_extension) {
	for (const char *extension : _font_extensions) {
		if (p_extension == extension) {
			return true;
		}
	}
	return false;
}

bool AssetLibrary::is_asset_path(const String &p_path) {
	return AssetPathRegistry::is_asset_path(p_path);
}

Error AssetLibrary::register_path(const String &p_name, const String &p_base_path, bool p_writable, bool p_import) {
	Vector<String> base_paths;
	base_paths.push_back(p_base_path);
	return register_paths(p_name, base_paths, p_writable, p_import);
}

Error AssetLibrary::register_paths(const String &p_name, const Vector<String> &p_base_paths, bool p_writable, bool p_import) {
	Error error = AssetPathRegistry::register_path(p_name, p_base_paths, p_writable, p_import);
	if (error == OK) {
		_forget_prefix(p_name);
		_notify_debugger_registered(p_name, p_writable, p_import);
	}
	return error;
}

void AssetLibrary::_forget_prefix(const String &p_name) {
	MutexLock lock(import_mutex);
	Vector<String> stale;
	for (const KeyValue<String, Ref<Resource>> &kv : cache) {
		if (kv.key.begins_with(p_name + "://")) {
			stale.push_back(kv.key);
		}
	}
	for (const String &key : stale) {
		cache.erase(key);
	}
}

void AssetLibrary::_notify_debugger_registered(const String &p_name, bool p_writable, bool p_import) const {
	Engine *engine = Engine::get_singleton();
	if (engine != nullptr && engine->is_editor_hint()) {
		return;
	}
	if (!EngineDebugger::is_active() || EngineDebugger::get_singleton() == nullptr) {
		return;
	}
	Array data;
	data.push_back(p_name);
	Array paths;
	for (const String &base : AssetPathRegistry::get_paths(p_name)) {
		paths.push_back(base);
	}
	data.push_back(paths);
	data.push_back(p_writable);
	data.push_back(p_import);
	EngineDebugger::get_singleton()->send_message("asset_library:register", data);
}

void AssetLibrary::_notify_debugger_unregistered(const String &p_name) const {
	Engine *engine = Engine::get_singleton();
	if (engine != nullptr && engine->is_editor_hint()) {
		return;
	}
	if (!EngineDebugger::is_active() || EngineDebugger::get_singleton() == nullptr) {
		return;
	}
	Array data;
	data.push_back(p_name);
	EngineDebugger::get_singleton()->send_message("asset_library:unregister", data);
}

bool AssetLibrary::unregister_path(const String &p_name) {
	_forget_prefix(p_name);
	const bool removed = AssetPathRegistry::unregister_path(p_name);
	if (removed) {
		_notify_debugger_unregistered(p_name);
	}
	return removed;
}

bool AssetLibrary::has_path(const String &p_name) const {
	return AssetPathRegistry::has_path(p_name);
}

String AssetLibrary::get_path(const String &p_name) const {
	return AssetPathRegistry::get_path(p_name);
}

Vector<String> AssetLibrary::get_base_paths(const String &p_name) const {
	return AssetPathRegistry::get_paths(p_name);
}

Vector<String> AssetLibrary::get_paths() const {
	return AssetPathRegistry::get_path_names();
}

String AssetLibrary::resolve_path(const String &p_path) const {
	const String preview_path = AssetPathRegistry::localize_preview_path(p_path);
	if (!preview_path.is_empty()) {
		return preview_path;
	}
	if (AssetPathRegistry::is_editor_mode() && AssetPathRegistry::is_asset_path(p_path)) {
		return p_path;
	}
	if (AssetPathRegistry::is_asset_path(p_path)) {
		return AssetPathRegistry::resolve(p_path);
	}
	return ProjectSettings::get_singleton()->globalize_path(p_path);
}

String AssetLibrary::localize_path(const String &p_absolute_path) const {
	return AssetPathRegistry::localize(p_absolute_path);
}

bool AssetLibrary::exists(const String &p_path) const {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return FileAccess::exists(p_path);
	}
	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return false;
	}
	return FileAccess::exists(absolute) || DirAccess::dir_exists_absolute(absolute) || ResourceLoader::exists(absolute);
}

PackedByteArray AssetLibrary::get_bytes(const String &p_path) const {
	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return PackedByteArray();
	}
	Ref<FileAccess> file = FileAccess::open(absolute, FileAccess::READ);
	if (file.is_null()) {
		return PackedByteArray();
	}
	return file->get_buffer(file->get_length());
}

String AssetLibrary::get_text(const String &p_path) const {
	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return String();
	}
	Ref<FileAccess> file = FileAccess::open(absolute, FileAccess::READ);
	if (file.is_null()) {
		return String();
	}
	return file->get_as_text();
}

String AssetLibrary::_cache_key(const String &p_source) const {
	return p_source.sha256_text();
}

String AssetLibrary::_cache_dir_absolute() const {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	return settings != nullptr ? settings->globalize_path(cache_directory) : cache_directory;
}

String AssetLibrary::_record_path(const String &p_key) const {
	return cache_directory.path_join(p_key + ".import");
}

String AssetLibrary::_artifact_path(const String &p_key) const {
	return cache_directory.path_join(p_key + ".res");
}

bool AssetLibrary::_record_matches(const String &p_key, const String &p_absolute, const String &p_source) const {
	ConfigFile record;
	if (record.load(_record_path(p_key)) != OK) {
		return false;
	}
	if (String(record.get_value("deps", "source", String())) != p_source) {
		return false;
	}
	if (String(record.get_value("deps", "absolute", String())) != p_absolute) {
		return false;
	}
	Ref<FileAccess> file = FileAccess::open(p_absolute, FileAccess::READ);
	if (file.is_null()) {
		return false;
	}
	const int64_t size = (int64_t)file->get_length();
	const int64_t modified = (int64_t)FileAccess::get_modified_time(p_absolute);
	return (int64_t)record.get_value("deps", "size", -1) == size && (int64_t)record.get_value("deps", "mtime", -1) == modified;
}

void AssetLibrary::_write_record(const String &p_key, const String &p_source, const String &p_absolute) const {
	Ref<FileAccess> file = FileAccess::open(p_absolute, FileAccess::READ);
	if (file.is_null()) {
		return;
	}
	const String extension = p_absolute.get_extension().to_lower();
	ConfigFile record;
	record.set_value("remap", "importer", "asset_library");
	record.set_value("remap", "type", is_font_extension(extension) ? "FontFile" : "ImageTexture");
	record.set_value("deps", "source", p_source);
	record.set_value("deps", "absolute", p_absolute);
	record.set_value("deps", "size", (int64_t)file->get_length());
	record.set_value("deps", "mtime", (int64_t)FileAccess::get_modified_time(p_absolute));
	record.set_value("output", "artifact", _artifact_path(p_key));
	DirAccess::make_dir_recursive_absolute(_cache_dir_absolute());
	record.save(_record_path(p_key));
}

Ref<Resource> AssetLibrary::_load_artifact(const String &p_key) const {
	const String artifact = _artifact_path(p_key);
	if (!FileAccess::exists(artifact)) {
		return Ref<Resource>();
	}
	return ResourceLoader::load(artifact);
}

Error AssetLibrary::_save_artifact(const String &p_key, const Ref<Resource> &p_resource) const {
	if (p_resource.is_null()) {
		return ERR_INVALID_PARAMETER;
	}
	DirAccess::make_dir_recursive_absolute(_cache_dir_absolute());
	return ResourceSaver::save(p_resource, _artifact_path(p_key));
}

Ref<Resource> AssetLibrary::_build_resource(const String &p_absolute, const Ref<Image> &p_image, const String &p_extension) const {
	if (import_handler != nullptr) {
		return import_handler(p_absolute, p_image, p_extension);
	}
	return p_image;
}

Ref<Resource> AssetLibrary::_import_sync(const String &p_source, const String &p_absolute) {
	const String key = _cache_key(p_source);
	if (_record_matches(key, p_absolute, p_source)) {
		Ref<Resource> artifact = _load_artifact(key);
		if (artifact.is_valid()) {
			return artifact;
		}
	}

	const String extension = p_absolute.get_extension().to_lower();
	Ref<Resource> result;
	bool built_from_source = false;
	if (is_image_extension(extension)) {
		if (FileAccess::exists(p_absolute)) {
			Ref<Image> image = Image::load_from_file(p_absolute);
			if (image.is_valid()) {
				result = _build_resource(p_absolute, image, extension);
				built_from_source = result.is_valid();
			}
		}
		if (result.is_null()) {
			result = ResourceLoader::load(p_absolute, "Texture2D");
		}
	} else if (is_font_extension(extension)) {
		if (FileAccess::exists(p_absolute)) {
			result = _build_resource(p_absolute, Ref<Image>(), extension);
			built_from_source = result.is_valid();
		}
		if (result.is_null()) {
			result = ResourceLoader::load(p_absolute, "Font");
		}
	}

	if (result.is_null()) {
		result = ResourceLoader::load(p_absolute);
	}

	if (result.is_valid() && built_from_source) {
		_save_artifact(key, result);
		_write_record(key, p_source, p_absolute);
	}
	return result;
}

Ref<Resource> AssetLibrary::load(const String &p_path, const String &p_type_hint) {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return ResourceLoader::load(p_path, p_type_hint);
	}

	{
		MutexLock lock(import_mutex);
		const Ref<Resource> *cached = cache.getptr(p_path);
		if (cached != nullptr) {
			return *cached;
		}
	}

	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return Ref<Resource>();
	}

	const String scheme = p_path.substr(0, p_path.find("://"));
	if (!AssetPathRegistry::is_import_enabled(scheme)) {
		return ResourceLoader::load(absolute, p_type_hint);
	}

	Ref<Resource> result = _import_sync(p_path, absolute);
	if (result.is_valid()) {
		MutexLock lock(import_mutex);
		cache[p_path] = result;
	}
	return result;
}

Ref<Resource> AssetLibrary::get_cached(const String &p_path) const {
	MutexLock lock(import_mutex);
	const Ref<Resource> *cached = cache.getptr(p_path);
	return cached != nullptr ? *cached : Ref<Resource>();
}

Error AssetLibrary::import_async(const String &p_path) {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return ERR_INVALID_PARAMETER;
	}
	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}
	WorkerThreadPool *worker_thread_pool = WorkerThreadPool::get_singleton();
	if (worker_thread_pool == nullptr) {
		return ERR_UNAVAILABLE;
	}

	int job_id = 0;
	{
		MutexLock lock(import_mutex);
		if (cache.has(p_path) || importing.has(p_path)) {
			return OK;
		}
		importing.insert(p_path);
		job_id = next_job_id++;
		ImportJob job;
		job.source = p_path;
		job.absolute = absolute;
		const String extension = absolute.get_extension().to_lower();
		job.image = is_image_extension(extension);
		job.font = is_font_extension(extension);
		jobs[job_id] = job;
		pending_imports++;
	}

	worker_thread_pool->add_task(callable_mp(this, &AssetLibrary::_run_import_task).bind(job_id), false, "AssetLibrary import");
	return OK;
}

void AssetLibrary::_run_import_task(int p_job_id) {
	ImportJob job;
	{
		MutexLock lock(import_mutex);
		const ImportJob *found = jobs.getptr(p_job_id);
		if (found == nullptr) {
			return;
		}
		job = *found;
	}

	if (job.image) {
		if (FileAccess::exists(job.absolute)) {
			job.image_data = Image::load_from_file(job.absolute);
		}
	} else if (!job.font) {
		job.resource = ResourceLoader::load(job.absolute);
		if (job.resource.is_null()) {
			job.failed = true;
			job.error = vformat("No loader found for '%s'.", job.absolute);
		}
	}

	{
		MutexLock lock(import_mutex);
		ImportJob *found = jobs.getptr(p_job_id);
		if (found == nullptr) {
			return;
		}
		found->image_data = job.image_data;
		found->resource = job.resource;
		found->failed = job.failed;
		found->error = job.error;
	}

	CallQueue *main_queue = MessageQueue::get_main_singleton();
	if (main_queue != nullptr) {
		main_queue->push_callable(callable_mp(this, &AssetLibrary::_finish_import_task).bind(p_job_id));
	} else {
		_finish_import_task(p_job_id);
	}
}

void AssetLibrary::_finish_import_task(int p_job_id) {
	ImportJob job;
	{
		MutexLock lock(import_mutex);
		ImportJob *found = jobs.getptr(p_job_id);
		if (found == nullptr) {
			return;
		}
		job = *found;
		jobs.erase(p_job_id);
		importing.erase(job.source);
		pending_imports--;
	}

	const String extension = job.absolute.get_extension().to_lower();
	Ref<Resource> result;
	if (!job.failed) {
		bool built_from_source = false;
		if (job.resource.is_valid()) {
			result = job.resource;
		} else if (job.image) {
			if (job.image_data.is_valid()) {
				result = _build_resource(job.absolute, job.image_data, extension);
				built_from_source = result.is_valid();
			}
			if (result.is_null()) {
				result = ResourceLoader::load(job.absolute, "Texture2D");
			}
		} else if (job.font) {
			if (FileAccess::exists(job.absolute)) {
				result = _build_resource(job.absolute, Ref<Image>(), extension);
				built_from_source = result.is_valid();
			}
			if (result.is_null()) {
				result = ResourceLoader::load(job.absolute, "Font");
			}
		}
		if (result.is_valid() && built_from_source) {
			const String key = _cache_key(job.source);
			_save_artifact(key, result);
			_write_record(key, job.source, job.absolute);
		}
	}

	if (result.is_valid()) {
		{
			MutexLock lock(import_mutex);
			cache[job.source] = result;
		}
		emit_signal(SNAME("import_completed"), job.source, result);
	} else {
		emit_signal(SNAME("import_failed"), job.source, job.error.is_empty() ? String("Import failed.") : job.error);
	}
}

Error AssetLibrary::import_directory_async(const String &p_path) {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return ERR_INVALID_PARAMETER;
	}
	const String absolute = AssetPathRegistry::resolve(p_path);
	if (absolute.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}
	Ref<DirAccess> directory = DirAccess::open(absolute);
	if (directory.is_null()) {
		return ERR_CANT_OPEN;
	}

	for (const String &file : directory->get_files()) {
		const String absolute_child = absolute.path_join(file);
		const String extension = absolute_child.get_extension().to_lower();
		if (is_image_extension(extension) || is_font_extension(extension)) {
			import_async(p_path.path_join(file));
		}
	}
	for (const String &subdirectory : directory->get_directories()) {
		if (subdirectory == "." || subdirectory == "..") {
			continue;
		}
		import_directory_async(p_path.path_join(subdirectory));
	}
	return OK;
}

bool AssetLibrary::is_importing(const String &p_path) const {
	MutexLock lock(import_mutex);
	return importing.has(p_path);
}

int AssetLibrary::get_pending_imports() const {
	MutexLock lock(import_mutex);
	return pending_imports;
}

void AssetLibrary::clear_cache() {
	{
		MutexLock lock(import_mutex);
		cache.clear();
	}
	DirAccess::remove_absolute(_cache_dir_absolute());
}

void AssetLibrary::set_cache_directory(const String &p_path) {
	MutexLock lock(import_mutex);
	cache_directory = p_path;
}

String AssetLibrary::get_cache_directory() const {
	return cache_directory;
}

void AssetLibrary::_bind_methods() {
	ClassDB::bind_method(D_METHOD("register_path", "name", "base_path", "writable", "import"), &AssetLibrary::register_path, DEFVAL(false), DEFVAL(true));
	ClassDB::bind_method(D_METHOD("register_paths", "name", "base_paths", "writable", "import"), &AssetLibrary::register_paths, DEFVAL(false), DEFVAL(true));
	ClassDB::bind_method(D_METHOD("unregister_path", "name"), &AssetLibrary::unregister_path);
	ClassDB::bind_method(D_METHOD("has_path", "name"), &AssetLibrary::has_path);
	ClassDB::bind_method(D_METHOD("get_path", "name"), &AssetLibrary::get_path);
	ClassDB::bind_method(D_METHOD("get_base_paths", "name"), &AssetLibrary::get_base_paths);
	ClassDB::bind_method(D_METHOD("get_paths"), &AssetLibrary::get_paths);

	ClassDB::bind_method(D_METHOD("resolve_path", "path"), &AssetLibrary::resolve_path);
	ClassDB::bind_method(D_METHOD("localize_path", "absolute_path"), &AssetLibrary::localize_path);
	ClassDB::bind_method(D_METHOD("exists", "path"), &AssetLibrary::exists);

	ClassDB::bind_method(D_METHOD("get_bytes", "path"), &AssetLibrary::get_bytes);
	ClassDB::bind_method(D_METHOD("get_text", "path"), &AssetLibrary::get_text);

	ClassDB::bind_method(D_METHOD("load", "path", "type_hint"), &AssetLibrary::load, DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("get_cached", "path"), &AssetLibrary::get_cached);
	ClassDB::bind_method(D_METHOD("import_async", "path"), &AssetLibrary::import_async);
	ClassDB::bind_method(D_METHOD("import_directory_async", "path"), &AssetLibrary::import_directory_async);
	ClassDB::bind_method(D_METHOD("is_importing", "path"), &AssetLibrary::is_importing);
	ClassDB::bind_method(D_METHOD("get_pending_imports"), &AssetLibrary::get_pending_imports);
	ClassDB::bind_method(D_METHOD("clear_cache"), &AssetLibrary::clear_cache);

	ClassDB::bind_method(D_METHOD("set_cache_directory", "path"), &AssetLibrary::set_cache_directory);
	ClassDB::bind_method(D_METHOD("get_cache_directory"), &AssetLibrary::get_cache_directory);

	ADD_SIGNAL(MethodInfo("import_completed", PropertyInfo(Variant::STRING, "path"), PropertyInfo(Variant::OBJECT, "resource", PROPERTY_HINT_RESOURCE_TYPE, "Resource")));
	ADD_SIGNAL(MethodInfo("import_failed", PropertyInfo(Variant::STRING, "path"), PropertyInfo(Variant::STRING, "message")));
}

Ref<Resource> ResourceFormatLoaderAssetLibrary::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_use_sub_threads, float *r_progress, CacheMode p_cache_mode) {
	if (r_error != nullptr) {
	}
	AssetLibrary *library = AssetLibrary::get_singleton();
	if (library == nullptr) {
		if (r_error != nullptr) {
		}
		return Ref<Resource>();
	}
	Ref<Resource> result = library->load(p_path);
	if (result.is_null() && r_error != nullptr) {
	}
	return result;
}

void ResourceFormatLoaderAssetLibrary::get_recognized_extensions(List<String> *p_extensions) const {
	for (const char *extension : _image_extensions) {
		p_extensions->push_back(extension);
	}
	for (const char *extension : _font_extensions) {
		p_extensions->push_back(extension);
	}
}

bool ResourceFormatLoaderAssetLibrary::recognize_path(const String &p_path, const String &p_for_type) const {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return false;
	}
	const String extension = p_path.get_extension().to_lower();
	return AssetLibrary::is_image_extension(extension) || AssetLibrary::is_font_extension(extension);
}

bool ResourceFormatLoaderAssetLibrary::exists(const String &p_path) const {
	AssetLibrary *library = AssetLibrary::get_singleton();
	return library != nullptr && library->exists(p_path);
}

bool ResourceFormatLoaderAssetLibrary::handles_type(const String &p_type) const {
	return p_type == "Texture2D" || p_type == "ImageTexture" || p_type == "Font" || p_type == "FontFile";
}

String ResourceFormatLoaderAssetLibrary::get_resource_type(const String &p_path) const {
	if (!AssetPathRegistry::is_asset_path(p_path)) {
		return String();
	}
	const String extension = p_path.get_extension().to_lower();
	if (AssetLibrary::is_font_extension(extension)) {
		return "FontFile";
	}
	if (AssetLibrary::is_image_extension(extension)) {
		return "ImageTexture";
	}
	return String();
}
