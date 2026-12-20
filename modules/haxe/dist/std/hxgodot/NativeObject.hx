package hxgodot;

import hxgodot.Native;

@:keep
class NativeObject {
	@:keep public static inline var SCRIPT_SENTINEL = "@hxgodot:script";

	@:keep public var __hxgodotId:String = "";

	public function new(?__engineClass:String) {
		var selfId = Native.scriptSelfId(this);
		if (selfId.length > 0) {
			__hxgodotId = selfId;
			return;
		}
		if (__engineClass == null || __engineClass == SCRIPT_SENTINEL) {
			return;
		}
		var id = Native.newObject(__engineClass);
		if (id.length > 0) {
			Native.bindWrapper(this, id);
		}
	}

	@:noCompletion public static function createScriptWrapper(wrapper:Dynamic, scriptPath:String, args:Array<Dynamic>):Void {
		var script = godot.GD.load(scriptPath);
		if (script == null) {
			godot.GD.push_error("Haxe: cannot load GDScript " + scriptPath);
			return;
		}
		instantiateScript(wrapper, script, args);
	}

	@:noCompletion public static function getInnerScript(scriptPath:String, innerPath:String):Dynamic {
		var current:Dynamic = godot.GD.load(scriptPath);
		if (current == null) {
			return null;
		}
		if (innerPath == null || innerPath.length == 0) {
			return current;
		}
		for (part in innerPath.split(".")) {
			if (!Std.isOfType(current, godot.Script)) {
				return null;
			}
			var constants = (cast current : godot.Script).get_script_constant_map();
			if (constants == null) {
				return null;
			}
			current = constants.get(part);
			if (current == null) {
				return null;
			}
		}
		return current;
	}

	@:noCompletion public static function createInnerScriptWrapper(wrapper:Dynamic, scriptPath:String, innerPath:String, args:Array<Dynamic>):Void {
		var script = getInnerScript(scriptPath, innerPath);
		if (script == null) {
			godot.GD.push_error("Haxe: cannot find the GDScript inner class '" + innerPath + "' in " + scriptPath);
			return;
		}
		instantiateScript(wrapper, script, args);
	}

	@:noCompletion static function instantiateScript(wrapper:Dynamic, script:Dynamic, args:Array<Dynamic>):Void {
		var trimmed = args == null ? [] : args.copy();
		while (trimmed.length > 0 && trimmed[trimmed.length - 1] == null) {
			trimmed.pop();
		}
		var object = script.callv("new", trimmed);
		if (object == null || !Std.isOfType(object, NativeObject)) {
			return;
		}
		var id = (cast object : NativeObject).__hxgodotId;
		if (id != null && id.length > 0) {
			Native.bindWrapper(wrapper, id);
		}
	}

	public function hxValid():Bool {
		return __hxgodotId.length > 0 && Native.isValid(__hxgodotId);
	}

	public function hxClassName():String {
		return __hxgodotId.length > 0 ? Native.className(__hxgodotId) : "";
	}

	public function hxCall(method:String, args:Array<Dynamic> = null):Dynamic {
		return Native.call(__hxgodotId, method, args == null ? [] : args);
	}

	public function hxGet(name:String):Dynamic {
		return Native.getProperty(__hxgodotId, name);
	}

	public function hxSet(name:String, value:Dynamic):Void {
		Native.setProperty(__hxgodotId, name, value);
	}

	public function hxHasMethod(method:String):Bool {
		return Native.hasMethod(__hxgodotId, method);
	}

	public function hxHasProperty(name:String):Bool {
		return Native.hasProperty(__hxgodotId, name);
	}

	public function hxSignal(name:String):godot.Signal {
		return godot.Signal.fromObject(this, name);
	}

	public function hxEquals(other:Dynamic):Bool {
		if (other == null) {
			return false;
		}
		var other_id:String = untyped other.__hxgodotId;
		return other_id != null && other_id.length > 0 && other_id == __hxgodotId;
	}

	public function toString():String {
		if (__hxgodotId.length == 0) {
			return "[unbound " + Type.getClassName(Type.getClass(this)) + "]";
		}
		return Native.className(__hxgodotId);
	}
}
