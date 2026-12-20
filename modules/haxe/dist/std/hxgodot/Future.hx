package hxgodot;

class Future<T> {
	public var result(default, null):T;
	public var error(default, null):Null<String>;
	public var completed(default, null):Bool = false;

	var callbacks:Array<T->Void> = [];
	var errorCallbacks:Array<String->Void> = [];

	public function new() {}

	public function complete(value:T):Void {
		if (completed) {
			return;
		}
		completed = true;
		result = value;
		var callbacks = this.callbacks;
		this.callbacks = [];
		errorCallbacks = [];
		for (callback in callbacks) {
			callback(value);
		}
	}

	public function fail(message:String):Void {
		if (completed) {
			return;
		}
		completed = true;
		error = message;
		callbacks = [];
		var errorCallbacks = this.errorCallbacks;
		this.errorCallbacks = [];
		for (callback in errorCallbacks) {
			callback(message);
		}
	}

	public function onComplete(callback:T->Void):Void {
		if (completed) {
			if (error == null) {
				callback(result);
			}
		} else {
			callbacks.push(callback);
		}
	}

	public function onError(callback:String->Void):Void {
		if (completed) {
			if (error != null) {
				callback(error);
			}
		} else {
			errorCallbacks.push(callback);
		}
	}

	public static function create<T>(run:(T->Void)->Void):Future<T> {
		var future = new Future<T>();
		run(future.complete);
		return future;
	}

	public static function value<T>(value:T):Future<T> {
		var future = new Future<T>();
		future.complete(value);
		return future;
	}

	public static function fromSignal<T>(signal:godot.Signal):Future<T> {
		var future = new Future<T>();
		var callable:godot.Callable = null;
		function handle(value:T):Void {
			signal.disconnect(callable);
			future.complete(value);
		}
		callable = godot.Callable.fromFunction(handle);
		signal.connect(callable);
		return future;
	}

	public static function fromSignal0(signal:godot.Signal):Future<Bool> {
		var future = new Future<Bool>();
		var callable:godot.Callable = null;
		function handle():Void {
			signal.disconnect(callable);
			future.complete(true);
		}
		callable = godot.Callable.fromFunction(handle);
		signal.connect(callable);
		return future;
	}

	public static function afterDelay(tree:godot.SceneTree, seconds:Float):Future<Bool> {
		return fromSignal0(tree.create_timer(seconds).timeout);
	}
}