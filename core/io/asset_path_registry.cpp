/**************************************************************************/
/*  asset_path_registry.cpp                                               */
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

#include "asset_path_registry.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/os/mutex.h"

static Mutex &_registry_mutex() {
	static Mutex mutex;
	return mutex;
}

static HashMap<String, AssetPathRegistry::Entry> &_registry() {
	static HashMap<String, AssetPathRegistry::Entry> entries;
	return entries;
}

static bool _split_scheme(const String &p_path, String &r_scheme, String &r_relative) {
	const int separator = p_path.find("://");
	if (separator <= 0) {
		return false;
	}
	const String scheme = p_path.substr(0, separator);
	if (!AssetPathRegistry::is_valid_name(scheme)) {
		return false;
	}
	if (AssetPathRegistry::is_reserved_name(scheme)) {
		return false;
	}
	r_scheme = scheme;
	r_relative = p_path.substr(separator + 3);
	return true;
}

static bool _is_within_base(const String &p_path, const String &p_base) {
	if (p_path == p_base) {
		return true;
	}
	const String prefix = p_base.ends_with("/") ? p_base : p_base + "/";
	return p_path.begins_with(prefix);
}

static String _relative_to_base(const String &p_path, const String &p_base) {
	if (p_path == p_base) {
		return String();
	}
	const String prefix = p_base.ends_with("/") ? p_base : p_base + "/";
	return p_path.substr(prefix.length());
}

static bool _normalize_base(const String &p_base_path, String &r_base_path) {
	String base_path = p_base_path.strip_edges().replace_char('\\', '/');
	if (base_path.is_empty()) {
		return false;
	}

	if (base_path.begins_with("res://") || base_path.begins_with("user://")) {
		base_path = base_path.simplify_path();
	} else if (base_path.is_relative_path()) {
		base_path = ("res://" + base_path).simplify_path();
	} else {
		base_path = base_path.simplify_path();
	}

	if (base_path.ends_with("/") && !base_path.ends_with("://")) {
		base_path = base_path.substr(0, base_path.length() - 1);
	}
	if (base_path.is_empty() || base_path == "res:/" || base_path == "user:/") {
		return false;
	}
	r_base_path = base_path;
	return true;
}

bool AssetPathRegistry::is_valid_name(const String &p_name) {
	if (p_name.is_empty()) {
		return false;
	}
	for (int i = 0; i < p_name.length(); i++) {
		const char32_t c = p_name[i];
		const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
		if (!valid) {
			return false;
		}
	}
	return true;
}

bool AssetPathRegistry::is_reserved_name(const String &p_name) {
	return p_name == "res" || p_name == "user" || p_name == "uid" || p_name == "pipe" || p_name == "libgodot";
}

bool AssetPathRegistry::is_editor_mode() {
	Engine *engine = Engine::get_singleton();
	return engine != nullptr && engine->is_editor_hint();
}

String AssetPathRegistry::preview_base(const String &p_name) {
	return "res://directories/" + p_name;
}

bool AssetPathRegistry::has_preview_folder(const String &p_name) {
	if (!is_valid_name(p_name) || is_reserved_name(p_name)) {
		return false;
	}
	return DirAccess::dir_exists_absolute(preview_base(p_name));
}

String AssetPathRegistry::localize_preview_path(const String &p_path) {
	String path = p_path.replace_char('\\', '/');
	String res_path;
	if (path.begins_with("res://")) {
		res_path = path.simplify_path();
	} else if (!path.is_absolute_path() && path.begins_with("directories/")) {
		res_path = ("res://" + path).simplify_path();
	} else if (path.is_absolute_path()) {
		ProjectSettings *settings = ProjectSettings::get_singleton();
		if (settings == nullptr) {
			return String();
		}
		String resource_path = settings->get_resource_path().replace_char('\\', '/');
		resource_path = resource_path.simplify_path();
		if (resource_path.is_empty()) {
			Ref<DirAccess> cwd = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
			if (cwd.is_valid()) {
				resource_path = cwd->get_current_dir().replace_char('\\', '/').simplify_path();
			}
		}
		if (!resource_path.is_empty() && resource_path.ends_with("/")) {
			resource_path = resource_path.substr(0, resource_path.length() - 1);
		}
		if (resource_path.is_empty() || !path.begins_with(resource_path + "/")) {
			return String();
		}
		res_path = ("res://" + path.substr(resource_path.length() + 1)).simplify_path();
	} else {
		return String();
	}

	const String preview_root = "res://directories";
	if (!_is_within_base(res_path, preview_root)) {
		return String();
	}
	const String relative = _relative_to_base(res_path, preview_root);
	if (relative.is_empty()) {
		return String();
	}
	const int separator = relative.find("/");
	const String name = separator == -1 ? relative : relative.substr(0, separator);
	if (!is_valid_name(name) || is_reserved_name(name)) {
		return String();
	}
	const String rest = separator == -1 ? String() : relative.substr(separator + 1);
	return rest.is_empty() ? name + "://" : name + "://" + rest;
}

Error AssetPathRegistry::register_path(const String &p_name, const Vector<String> &p_base_paths, bool p_writable, bool p_import) {
	if (!is_valid_name(p_name) || is_reserved_name(p_name)) {
		return ERR_INVALID_PARAMETER;
	}
	if (p_base_paths.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}

	Vector<String> base_paths;
	for (const String &base : p_base_paths) {
		String normalized;
		if (!_normalize_base(base, normalized)) {
			return ERR_INVALID_PARAMETER;
		}
		if (!base_paths.has(normalized)) {
			base_paths.push_back(normalized);
		}
	}
	if (base_paths.is_empty()) {
		return ERR_INVALID_PARAMETER;
	}

	if (p_writable) {
		for (const String &base : base_paths) {
			DirAccess::make_dir_recursive_absolute(base);
		}
	}

	MutexLock lock(_registry_mutex());
	Entry &entry = _registry()[p_name];
	entry.base_paths = base_paths;
	entry.writable = p_writable;
	entry.import = p_import;
	return OK;
}

Error AssetPathRegistry::register_path(const String &p_name, const String &p_base_path, bool p_writable, bool p_import) {
	Vector<String> base_paths;
	base_paths.push_back(p_base_path);
	return register_path(p_name, base_paths, p_writable, p_import);
}

bool AssetPathRegistry::unregister_path(const String &p_name) {
	MutexLock lock(_registry_mutex());
	return _registry().erase(p_name);
}

void AssetPathRegistry::clear() {
	MutexLock lock(_registry_mutex());
	_registry().clear();
}

bool AssetPathRegistry::has_path(const String &p_name) {
	MutexLock lock(_registry_mutex());
	return _registry().has(p_name);
}

String AssetPathRegistry::get_path(const String &p_name) {
	MutexLock lock(_registry_mutex());
	const Entry *entry = _registry().getptr(p_name);
	if (entry == nullptr || entry->base_paths.is_empty()) {
		return String();
	}
	return entry->base_paths[0];
}

Vector<String> AssetPathRegistry::get_paths(const String &p_name) {
	MutexLock lock(_registry_mutex());
	const Entry *entry = _registry().getptr(p_name);
	return entry != nullptr ? entry->base_paths : Vector<String>();
}

bool AssetPathRegistry::is_writable(const String &p_name) {
	MutexLock lock(_registry_mutex());
	const Entry *entry = _registry().getptr(p_name);
	return entry != nullptr && entry->writable;
}

bool AssetPathRegistry::is_import_enabled(const String &p_name) {
	{
		MutexLock lock(_registry_mutex());
		const Entry *entry = _registry().getptr(p_name);
		if (entry != nullptr) {
			return entry->import;
		}
	}
	return has_preview_folder(p_name);
}

Vector<String> AssetPathRegistry::get_path_names() {
	Vector<String> names;
	MutexLock lock(_registry_mutex());
	for (const KeyValue<String, Entry> &kv : _registry()) {
		names.push_back(kv.key);
	}
	names.sort();
	return names;
}

bool AssetPathRegistry::is_asset_path(const String &p_path) {
	String scheme;
	String relative;
	if (!_split_scheme(p_path, scheme, relative)) {
		return false;
	}
	{
		MutexLock lock(_registry_mutex());
		if (_registry().has(scheme)) {
			return true;
		}
	}
	return has_preview_folder(scheme);
}

String AssetPathRegistry::resolve(const String &p_path) {
	String scheme;
	String relative;
	if (!_split_scheme(p_path, scheme, relative)) {
		return p_path;
	}

	if (relative.is_absolute_path() || relative.begins_with("/")) {
		return String();
	}
	relative = relative.simplify_path();
	if (relative == ".." || relative.begins_with("../") || relative.ends_with("/..") || relative.contains("/../")) {
		return String();
	}

	const bool preview_folder = has_preview_folder(scheme);
	String preview_candidate;
	if (preview_folder) {
		const String base = preview_base(scheme);
		preview_candidate = relative.is_empty() ? base : base.path_join(relative);
		preview_candidate = preview_candidate.simplify_path();
		if (!_is_within_base(preview_candidate, base)) {
			return String();
		}
		if (FileAccess::exists(preview_candidate) || DirAccess::dir_exists_absolute(preview_candidate) || ResourceLoader::exists(preview_candidate)) {
			return preview_candidate;
		}
	}

	Entry entry;
	bool registered = false;
	{
		MutexLock lock(_registry_mutex());
		const Entry *found = _registry().getptr(scheme);
		if (found != nullptr) {
			entry = *found;
			registered = true;
		}
	}

	if (!registered) {
		if (preview_folder) {
			return preview_candidate;
		}
		return p_path;
	}

	String first_candidate;
	String writable_candidate;
	for (const String &base : entry.base_paths) {
		String candidate = relative.is_empty() ? base : base.path_join(relative);
		candidate = candidate.simplify_path();
		if (!_is_within_base(candidate, base)) {
			continue;
		}
		if (first_candidate.is_empty()) {
			first_candidate = candidate;
		}
		if (entry.writable && writable_candidate.is_empty()) {
			writable_candidate = candidate;
		}
		if (FileAccess::exists(candidate) || DirAccess::dir_exists_absolute(candidate) || ResourceLoader::exists(candidate)) {
			return candidate;
		}
	}

	if (preview_folder && !preview_candidate.is_empty()) {
		return preview_candidate;
	}
	if (!writable_candidate.is_empty()) {
		return writable_candidate;
	}
	return first_candidate;
}

String AssetPathRegistry::localize(const String &p_absolute_path) {
	const String preview_path = localize_preview_path(p_absolute_path);
	if (!preview_path.is_empty()) {
		return preview_path;
	}
	if (!p_absolute_path.is_absolute_path() && !p_absolute_path.begins_with("res://") && !p_absolute_path.begins_with("user://")) {
		return p_absolute_path;
	}

	String best_name;
	String best_base;
	{
		MutexLock lock(_registry_mutex());
		for (const KeyValue<String, Entry> &kv : _registry()) {
			for (const String &base : kv.value.base_paths) {
				if (_is_within_base(p_absolute_path, base) && base.length() > best_base.length()) {
					best_base = base;
					best_name = kv.key;
				}
			}
		}
	}

	if (best_name.is_empty()) {
		return p_absolute_path;
	}

	const String relative = _relative_to_base(p_absolute_path, best_base);
	return relative.is_empty() ? best_name + "://" : best_name + "://" + relative;
}

String AssetPathRegistry::to_asset_path(const String &p_path, const String &p_name) {
	if (!is_valid_name(p_name) || is_reserved_name(p_name)) {
		return p_path;
	}
	if (p_path.begins_with(p_name + "://")) {
		return p_path;
	}

	{
		MutexLock lock(_registry_mutex());
		const Entry *entry = _registry().getptr(p_name);
		if (entry != nullptr) {
			for (const String &base : entry->base_paths) {
				if (_is_within_base(p_path, base)) {
					const String relative = _relative_to_base(p_path, base);
					return relative.is_empty() ? p_name + "://" : p_name + "://" + relative;
				}
			}
		}
	}

	if (p_path.begins_with("res://")) {
		return p_name + "://" + p_path.substr(6);
	}
	if (p_path.begins_with("user://")) {
		return p_name + "://" + p_path.substr(7);
	}
	return p_path;
}
