package hxgodot;

@:include("hxgodot_glue.h")
@:buildXml('
<files id="haxe">
  <compilerflag value="-I${hxgodot_native}" />
</files>
<files id="hxgodot_glue" dir="${hxgodot_native}">
  <compilerflag value="-I${hxgodot_native}" />
  <file name="glue.cpp" />
</files>
<target id="haxe">
  <files id="hxgodot_glue" />
</target>
')
@:keep
extern class Native {
	@:native("hxgodot_haxe_call")
	public static function call(objectId:String, method:String, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_call_static")
	public static function callStatic(className:String, method:String, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_get_property")
	public static function getProperty(objectId:String, name:String):Dynamic;

	@:native("hxgodot_haxe_set_property")
	public static function setProperty(objectId:String, name:String, value:Dynamic):Void;

	@:native("hxgodot_haxe_has_method")
	public static function hasMethod(objectId:String, method:String):Bool;

	@:native("hxgodot_haxe_has_property")
	public static function hasProperty(objectId:String, name:String):Bool;

	@:native("hxgodot_haxe_variant_call")
	public static function variantCall(target:Dynamic, method:String, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_variant_call_static")
	public static function variantCallStatic(typeName:String, method:String, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_variant_call_mutating")
	public static function variantCallMutating(target:Dynamic, method:String, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_get_member")
	public static function getMember(target:Dynamic, name:String):Dynamic;

	@:native("hxgodot_haxe_set_member")
	public static function setMember(target:Dynamic, name:String, value:Dynamic):Void;

	@:native("hxgodot_haxe_value_equal")
	public static function valueEqual(a:Dynamic, b:Dynamic):Bool;

	@:native("hxgodot_haxe_value_compare")
	public static function valueCompare(a:Dynamic, b:Dynamic):Int;

	@:native("hxgodot_haxe_create_object")
	public static function createObject(className:String):Dynamic;

	@:native("hxgodot_haxe_singleton")
	public static function singleton(name:String):Dynamic;

	@:native("hxgodot_haxe_is_valid")
	public static function isValid(objectId:String):Bool;

	@:native("hxgodot_haxe_class_name")
	public static function className(objectId:String):String;

	@:native("hxgodot_haxe_is_ref_counted")
	public static function isRefCounted(objectId:String):Bool;

	@:native("hxgodot_haxe_update_texture")
	public static function updateTexture(textureId:String, pixels:cpp.RawPointer<cpp.Char>, size:Int, width:Int, height:Int, format:Int):Bool;

	@:native("hxgodot_haxe_push_audio_frames")
	public static function pushAudioFrames(playbackId:String, samples:cpp.RawPointer<cpp.Char>, frames:Int, channels:Int):Int;

	@:native("hxgodot_haxe_file_open")
	public static function fileOpen(path:String):Int;

	@:native("hxgodot_haxe_file_size")
	public static function fileSize(handle:Int):haxe.Int64;

	@:native("hxgodot_haxe_file_read")
	public static function fileRead(handle:Int, out:cpp.RawPointer<cpp.Char>, size:Int):Int;

	@:native("hxgodot_haxe_file_seek")
	public static function fileSeek(handle:Int, position:haxe.Int64):Int;

	@:native("hxgodot_haxe_file_close")
	public static function fileClose(handle:Int):Void;

	@:native("hxgodot_haxe_audio_stream_open")
	public static function audioStreamOpen(mixRate:Float, bufferLength:Float, targetLength:Float):Int;

	@:native("hxgodot_haxe_audio_stream_attach")
	public static function audioStreamAttach(handle:Int, playerId:String):Bool;

	@:native("hxgodot_haxe_audio_stream_write")
	public static function audioStreamWrite(handle:Int, samples:cpp.RawPointer<cpp.Char>, frames:Int, channels:Int):Int;

	@:native("hxgodot_haxe_audio_stream_buffered")
	public static function audioStreamBuffered(handle:Int):Int;

	@:native("hxgodot_haxe_audio_stream_reset")
	public static function audioStreamReset(handle:Int):Void;

	@:native("hxgodot_haxe_audio_stream_stat")
	public static function audioStreamStat(handle:Int, which:Int):Int;

	@:native("hxgodot_haxe_audio_stream_close")
	public static function audioStreamClose(handle:Int):Void;

	@:native("hxgodot_haxe_script_self_id")
	public static function scriptSelfId(wrapper:Dynamic):String;

	@:native("hxgodot_haxe_new_object")
	public static function newObject(className:String):String;

	@:native("hxgodot_haxe_bind_wrapper")
	public static function bindWrapper(wrapper:Dynamic, objectId:String):Void;

	@:native("hxgodot_haxe_in_script_creation")
	public static function inScriptCreation():Bool;

	@:native("hxgodot_haxe_store_closure")
	public static function storeClosure(fn:Dynamic):Int;

	@:native("hxgodot_haxe_call_closure")
	public static function callClosure(closureId:Int, args:Array<Dynamic>):Dynamic;

	@:native("hxgodot_haxe_attach_closure_finalizer")
	public static function attachClosureFinalizer(wrapper:Dynamic, closureId:Int):Void;

	@:native("hxgodot_haxe_attach_handle_finalizer")
	public static function attachHandleFinalizer(wrapper:Dynamic, handle:Int):Void;

	@:native("hxgodot_haxe_log")
	public static function log(level:Int, message:String):Void;

	@:native("hxgodot_haxe_engine_version")
	public static function engineVersion():String;

	@:native("hxgodot_haxe_type_name")
	public static function typeName(value:Dynamic):String;
}
