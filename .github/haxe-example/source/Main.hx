package;

import godot.GD;
import godot.Node2D;
import godot.Vector2;

class Main extends Node2D {
	@:export var speed:Float = 12.0;

	override public function _ready():Void {
		var start = new Vector2(1.0, 2.0);
		position = start;
		position.x = 42.0;
		GD.print('haxe-example position=' + position.x + ' speed=' + speed);
	}
}
