
package godot;

import hxgodot.Native;

@:keep
class HaxeSyntaxHighlighter extends godot.EditorSyntaxHighlighter {
	public function new(?__engineClass:String) {
		super(__engineClass == null ? "HaxeSyntaxHighlighter" : __engineClass);
	}
}
