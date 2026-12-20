package hxgodot;

import godot.Callable;
import godot.PackedByteArray;
import godot.PackedStringArray;
import godot.Resource;

class AssetLibrary {
	@:noCompletion static function getSingleton():godot.Object {
		return cast Native.singleton("AssetLibrary");
	}

	@:noCompletion static function call(method:String, args:Array<Dynamic>):Dynamic {
		return Native.call(getSingleton().__hxgodotId, method, args);
	}

	public static function instance():godot.Object {
		return getSingleton();
	}

	public static function registerPath(name:String, basePath:String, writable:Bool = false, importAssets:Bool = true):godot.GD.Error {
		return cast call("register_path", [name, basePath, writable, importAssets]);
	}

	public static function registerPaths(name:String, basePaths:Array<String>, writable:Bool = false, importAssets:Bool = true):godot.GD.Error {
		return cast call("register_paths", [name, godot.PackedStringArray.fromArray(cast basePaths), writable, importAssets]);
	}

	public static function unregisterPath(name:String):Bool {
		return cast call("unregister_path", [name]);
	}

	public static function hasPath(name:String):Bool {
		return cast call("has_path", [name]);
	}

	public static function getPath(name:String):String {
		return cast call("get_path", [name]);
	}

	public static function getBasePaths(name:String):PackedStringArray {
		return cast call("get_base_paths", [name]);
	}

	public static function getPaths():PackedStringArray {
		return cast call("get_paths", []);
	}

	public static function resolvePath(path:String):String {
		return cast call("resolve_path", [path]);
	}

	public static function localizePath(absolutePath:String):String {
		return cast call("localize_path", [absolutePath]);
	}

	public static function exists(path:String):Bool {
		return cast call("exists", [path]);
	}

	public static function getBytes(path:String):PackedByteArray {
		return cast call("get_bytes", [path]);
	}

	public static function getText(path:String):String {
		return cast call("get_text", [path]);
	}

	public static function load(path:String, typeHint:String = ""):Resource {
		return cast call("load", [path, typeHint]);
	}

	public static function getCached(path:String):Resource {
		return cast call("get_cached", [path]);
	}

	public static function loadAsync<T:Resource>(path:String):Future<T> {
		var future = new Future<T>();
		var cached = getCached(path);
		if (cached != null) {
			future.complete(cast cached);
			return future;
		}
		var onDone:Callable = null;
		var onFailed:Callable = null;
		function finish(resource:Resource, message:String):Void {
			if (onDone != null) {
				instance().disconnect("import_completed", onDone);
				onDone = null;
			}
			if (onFailed != null) {
				instance().disconnect("import_failed", onFailed);
				onFailed = null;
			}
			if (message != null) {
				godot.GD.push_warning("AssetLibrary: " + path + " could not be imported: " + message);
				future.complete(null);
			} else {
				future.complete(cast resource);
			}
		}
		onDone = Callable.fromFunction(function(importedPath:String, resource:Resource):Void {
			if (importedPath == path) {
				finish(resource, null);
			}
		});
		onFailed = Callable.fromFunction(function(importedPath:String, message:String):Void {
			if (importedPath == path) {
				finish(null, message);
			}
		});
		instance().connect("import_completed", onDone);
		instance().connect("import_failed", onFailed);
		var error = importAsync(path);
		if (error != godot.GD.Error.OK) {
			finish(null, "import_async returned " + error);
		}
		return future;
	}

	public static function importAsync(path:String):godot.GD.Error {
		return cast call("import_async", [path]);
	}

	public static function importDirectoryAsync(path:String):godot.GD.Error {
		return cast call("import_directory_async", [path]);
	}

	public static function isImporting(path:String):Bool {
		return cast call("is_importing", [path]);
	}

	public static function getPendingImports():Int {
		return cast call("get_pending_imports", []);
	}

	public static function clearCache():Void {
		call("clear_cache", []);
	}

	public static function setCacheDirectory(path:String):Void {
		call("set_cache_directory", [path]);
	}

	public static function getCacheDirectory():String {
		return cast call("get_cache_directory", []);
	}
}
