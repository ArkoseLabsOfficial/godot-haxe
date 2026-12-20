package hxgodot;

import godot.Callable;
import godot.Object;
import godot.Signal;

class Coroutine {
	static inline var SIGNAL = "hxgodot_completed";

	static var pending:Array<Object> = [];

	public static function toFuture<T>(result:Dynamic):Future<T> {
		var future = new Future<T>();
		if (!isCoroutineState(result)) {
			future.complete(cast result);
			return future;
		}
		var state:Object = cast result;
		pending.push(state);
		var signal:Signal = Signal.fromObject(state, "completed");
		var callable:Callable = null;
		var done = false;
		callable = Callable.fromFunction(function(value:Dynamic):Void {
			if (done) {
				return;
			}
			done = true;
			signal.disconnect(callable);
			pending.remove(state);
			future.complete(cast value);
		});
		signal.connect(callable);
		return future;
	}

	static function isCoroutineState(value:Dynamic):Bool {
		if (!Std.isOfType(value, Object)) {
			return false;
		}
		return (cast value : Object).get_class() == "GDScriptFunctionState";
	}

	public static function toSignal<T>(future:Future<T>):Signal {
		var source = new godot.RefCounted();
		source.add_user_signal(SIGNAL);
		pending.push(source);
		future.onComplete(function(_) {
			source.emit_signal(SIGNAL);
			pending.remove(source);
		});
		return Signal.fromObject(source, SIGNAL);
	}

	public static function bridge(value:Dynamic):Dynamic {
		if (Std.isOfType(value, Future)) {
			return toSignal(cast value);
		}
		return value;
	}
}