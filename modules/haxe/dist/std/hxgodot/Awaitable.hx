package hxgodot;

import godot.Callable;
import godot.Signal;

class Awaitable {
	@:overload(function<T>(future:Future<T>, callback:T->Void):Void {})
	public static function on(asyncable:Dynamic, callback:Dynamic->Void):Void {
		if (Std.isOfType(asyncable, Signal)) {
			awaitSignal(cast asyncable, callback);
			return;
		}
		if (Std.isOfType(asyncable, Future)) {
			(cast asyncable : Future<Dynamic>).onComplete(callback);
			return;
		}
		if (Std.isOfType(asyncable, godot.SceneTreeTimer)) {
			awaitSignal((cast asyncable : godot.SceneTreeTimer).timeout, callback);
			return;
		}
		godot.GD.push_warning("hxgodot: await() on a value that is not a Future, Signal or SceneTreeTimer; continuing immediately.");
		callback(null);
	}

	static function awaitSignal(signal:Signal, callback:Dynamic->Void):Void {
		var callable:Callable = null;
		var done = false;
		callable = Callable.fromFunction(function(value:Dynamic):Void {
			if (done) {
				return;
			}
			done = true;
			signal.disconnect(callable);
			callback(value);
		});
		signal.connect(callable);
	}
}