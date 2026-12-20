package;

import godot.GD;
import godot.Node2D;
import godot.Vector2;
import hxgodot.AssetLibrary;

class Main extends Node2D {
	@:export var speed:Float = 12.0;

	override public function _ready():Void {
		var start = new Vector2(1.0, 2.0);
		position = start;
		position.x = 42.0;
		GD.print('haxe-example position=' + position.x + ' speed=' + speed);

		AssetLibrary.registerPaths("ci", ["res://", "user://"], false);

		var handler:godot.Callable = settle;
		var bridged = handler.call();
		GD.print('haxe-example callable valid=' + handler.is_valid()
			+ ' bridged=' + Std.isOfType(bridged, godot.Signal));
	}

	@:async function settle():Int {
		await(get_tree().create_timer(0.01).timeout);
		var texture = await(AssetLibrary.loadAsync("ci://icon.png"));
		GD.print('haxe-example await result=' + (texture == null ? "null" : "loaded"));
		return texture == null ? 0 : 1;
	}
}
