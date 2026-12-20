
package godot;

import hxgodot.Native;

@:keep
class HaxeLanguage extends godot.ScriptLanguage {
	public function new(?__engineClass:String) {
		super(__engineClass == null ? "HaxeLanguage" : __engineClass);
	}
}
