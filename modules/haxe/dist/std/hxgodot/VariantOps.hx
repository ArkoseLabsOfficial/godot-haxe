package hxgodot;

import hxgodot.Native;

class VariantOps {
	public static inline function equal(a:Dynamic, b:Dynamic):Bool {
		return Native.valueEqual(a, b);
	}

	public static inline function sameKey(a:Dynamic, b:Dynamic):Bool {
		return Native.valueEqual(a, b);
	}

	public static function compare(a:Dynamic, b:Dynamic):Int {
		return Native.valueCompare(a, b);
	}

	public static function toArray(value:Dynamic):Array<Dynamic> {
		if (value == null) {
			return null;
		}
		if (Std.isOfType(value, Array)) {
			return value;
		}
		var data:Array<Dynamic> = untyped value.__data;
		if (data != null) {
			return data.copy();
		}
		var keys:Array<Dynamic> = untyped value.__keys;
		if (keys != null) {
			return keys.copy();
		}
		return null;
	}

	public static function typeName(value:Dynamic):String {
		return Native.typeName(value);
	}
}
