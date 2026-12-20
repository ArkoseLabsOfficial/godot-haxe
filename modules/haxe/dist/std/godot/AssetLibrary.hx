
package godot;

import hxgodot.Native;

@:keep
class AssetLibrary extends godot.Object {
	public function new(?__engineClass:String) {
		super(__engineClass == null ? "AssetLibrary" : __engineClass);
	}

	public static function instance():godot.AssetLibrary {
		return cast Native.singleton("AssetLibrary");
	}

	public static var singleton(get, never):godot.AssetLibrary;
	@:noCompletion static function get_singleton():godot.AssetLibrary {
		return cast Native.singleton("AssetLibrary");
	}

	public function register_path(name:String, base_path:String, writable:Bool = false, import_:Bool = true):godot.GD.Error {
		return cast Native.call(__hxgodotId, "register_path", [name, base_path, writable, import_]);
	}

	public function register_paths(name:String, base_paths:godot.PackedStringArray, writable:Bool = false, import_:Bool = true):godot.GD.Error {
		return cast Native.call(__hxgodotId, "register_paths", [name, base_paths, writable, import_]);
	}

	public function unregister_path(name:String):Bool {
		return cast Native.call(__hxgodotId, "unregister_path", [name]);
	}

	public function has_path(name:String):Bool {
		return cast Native.call(__hxgodotId, "has_path", [name]);
	}

	public function get_path(name:String):String {
		return cast Native.call(__hxgodotId, "get_path", [name]);
	}

	public function get_base_paths(name:String):godot.PackedStringArray {
		return cast Native.call(__hxgodotId, "get_base_paths", [name]);
	}

	public function get_paths():godot.PackedStringArray {
		return cast Native.call(__hxgodotId, "get_paths", []);
	}

	public function resolve_path(path:String):String {
		return cast Native.call(__hxgodotId, "resolve_path", [path]);
	}

	public function localize_path(absolute_path:String):String {
		return cast Native.call(__hxgodotId, "localize_path", [absolute_path]);
	}

	public function exists(path:String):Bool {
		return cast Native.call(__hxgodotId, "exists", [path]);
	}

	public function get_bytes(path:String):godot.PackedByteArray {
		return cast Native.call(__hxgodotId, "get_bytes", [path]);
	}

	public function get_text(path:String):String {
		return cast Native.call(__hxgodotId, "get_text", [path]);
	}

	public function load(path:String, type_hint:String = ""):godot.Resource {
		return cast Native.call(__hxgodotId, "load", [path, type_hint]);
	}

	public function get_cached(path:String):godot.Resource {
		return cast Native.call(__hxgodotId, "get_cached", [path]);
	}

	public function import_async(path:String):godot.GD.Error {
		return cast Native.call(__hxgodotId, "import_async", [path]);
	}

	public function import_directory_async(path:String):godot.GD.Error {
		return cast Native.call(__hxgodotId, "import_directory_async", [path]);
	}

	public function is_importing(path:String):Bool {
		return cast Native.call(__hxgodotId, "is_importing", [path]);
	}

	public function get_pending_imports():Int {
		return cast Native.call(__hxgodotId, "get_pending_imports", []);
	}

	public function clear_cache():Void {
		Native.call(__hxgodotId, "clear_cache", []);
	}

	public function set_cache_directory(path:String):Void {
		Native.call(__hxgodotId, "set_cache_directory", [path]);
	}

	public function get_cache_directory():String {
		return cast Native.call(__hxgodotId, "get_cache_directory", []);
	}

	public var import_completed(get, never):godot.Signal;
	@:noCompletion function get_import_completed():godot.Signal {
		return godot.Signal.fromObject(this, "import_completed");
	}
	@:keep public static inline var SIGNAL_IMPORT_COMPLETED:String = "import_completed";

	public var import_failed(get, never):godot.Signal;
	@:noCompletion function get_import_failed():godot.Signal {
		return godot.Signal.fromObject(this, "import_failed");
	}
	@:keep public static inline var SIGNAL_IMPORT_FAILED:String = "import_failed";
}
