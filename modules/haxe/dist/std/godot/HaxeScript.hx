
package godot;

import hxgodot.Native;

@:keep
class HaxeScript extends godot.Script {
	public function new(?__engineClass:String) {
		super(__engineClass == null ? "HaxeScript" : __engineClass);
	}

	public function load_source_code(path:String):godot.GD.Error {
		return cast Native.call(__hxgodotId, "load_source_code", [path]);
	}
}
