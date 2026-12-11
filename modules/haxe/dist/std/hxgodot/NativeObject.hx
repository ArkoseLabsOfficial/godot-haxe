package hxgodot;

import hxgodot.Native;

@:keep
class NativeObject {
	@:keep public var __hxgodotId:String = "";

	public function new(?__engineClass:String) {
		if (__engineClass == null) {
			return;
		}
		var selfId = Native.scriptSelfId(this);
		if (selfId.length > 0) {
			__hxgodotId = selfId;
			return;
		}
		var id = Native.newObject(__engineClass);
		if (id.length > 0) {
			Native.bindWrapper(this, id);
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
