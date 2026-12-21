package;

import godot.Button;
import godot.Control;
import godot.FileAccess;
import godot.GD;
import godot.Label;
import godot.Node2D;
import godot.OS;
import godot.Vector2;
import hxgodot.AssetLibrary;

class Main extends Control {
	static inline var LOG_PATH = "user://logs/godot.log";
	static inline var EXPORT_PATH = "user://haxe-example-log.txt";

	@:export var speed:Float = 12.0;

	var click_count:Int = 0;
	var message_index:Int = 0;
	var messages:Array<String> = [
		"Press a button to see Haxe code update this text.",
		"Haxe changed this text without reloading the scene.",
		"Godot Callables dispatch these button clicks to Haxe.",
		"Async Haxe code loads the project icon with AssetLibrary.",
		"Logs are written by the engine and can be exported below."
	];

	var message_label:Label;
	var counter_label:Label;
	var status_label:Label;
	var log_preview:Label;
	var smoke_test:Bool = false;
	var asset_loaded:Bool = false;

	override public function _ready():Void {
		message_label = get_node("Margin/Layout/Message", Label);
		counter_label = get_node("Margin/Layout/Counter", Label);
		status_label = get_node("Margin/Layout/LogStatus", Label);
		log_preview = get_node("Margin/Layout/LogPreview", Label);

		get_node("Margin/Layout/Buttons/Click", Button).connect("pressed", _on_click);
		get_node("Margin/Layout/Buttons/ChangeText", Button).connect("pressed", _on_change_text);
		get_node("Margin/Layout/Buttons/Reset", Button).connect("pressed", _on_reset);
		get_node("Margin/Layout/Buttons/ExportLogs", Button).connect("pressed", _on_export_logs);

		var marker = new Node2D();
		marker.position = new Vector2(1.0, 2.0);
		marker.position.x = 42.0;
		GD.print('haxe-example position=' + marker.position.x + ' speed=' + speed);
		marker.queue_free();

		AssetLibrary.registerPaths("ci", ["res://", "user://"], false);

		var handler:godot.Callable = settle;
		var bridged = handler.call();
		GD.print('haxe-example callable valid=' + handler.is_valid()
			+ ' bridged=' + Std.isOfType(bridged, godot.Signal));

		_refresh_labels();
		_refresh_preview();
		smoke_test = _has_user_arg("--smoke-test");
	}

	function _run_smoke_test():Void {
		var before = message_label.text;
		get_node("Margin/Layout/Buttons/ChangeText", Button).emit_signal("pressed");
		var after = message_label.text;
		get_node("Margin/Layout/Buttons/Click", Button).emit_signal("pressed");
		get_node("Margin/Layout/Buttons/ExportLogs", Button).emit_signal("pressed");
		var exported = FileAccess.get_file_as_string(EXPORT_PATH);
		var ok = before != after
			&& click_count == 1
			&& asset_loaded
			&& exported.indexOf("haxe-example click=1") >= 0
			&& exported.indexOf("haxe-example text=") >= 0
			&& exported.indexOf("haxe-example exporting logs") >= 0;
		GD.print('haxe-example smoke=' + (ok ? "ok" : "failed")
			+ ' label_changed=' + (before != after)
			+ ' clicks=' + click_count
			+ ' asset_loaded=' + asset_loaded
			+ ' export_bytes=' + exported.length);
		AssetLibrary.clearCache();
		get_tree().quit(ok ? 0 : 1);
	}

	static function _has_user_arg(flag:String):Bool {
		var args = OS.singleton.get_cmdline_user_args();
		for (i in 0...args.size()) {
			if (Std.string(args.get(i)) == flag) {
				return true;
			}
		}
		return false;
	}

	function _current_message():String {
		return messages[message_index % messages.length];
	}

	function _refresh_labels():Void {
		message_label.text = _current_message();
		counter_label.text = "Clicks: " + click_count + "   Speed: " + speed;
	}

	function _refresh_preview():Void {
		var text = FileAccess.get_file_as_string(LOG_PATH);
		if (text.length == 0) {
			log_preview.text = "(engine log file is empty; file logging is enabled in project.godot)";
			return;
		}
		var start = text.length > 1600 ? text.length - 1600 : 0;
		log_preview.text = text.substr(start);
	}

	function _on_click():Void {
		click_count++;
		GD.print('haxe-example click=' + click_count + ' message=' + _current_message());
		_refresh_labels();
		_refresh_preview();
	}

	function _on_change_text():Void {
		message_index = (message_index + 1) % messages.length;
		GD.print('haxe-example text=' + _current_message());
		_refresh_labels();
		_refresh_preview();
	}

	function _on_reset():Void {
		click_count = 0;
		message_index = 0;
		GD.print('haxe-example reset');
		status_label.text = "Logs: " + LOG_PATH + "  ->  export writes " + EXPORT_PATH;
		_refresh_labels();
		_refresh_preview();
	}

	function _on_export_logs():Void {
		GD.print('haxe-example exporting logs');
		var log_text = FileAccess.get_file_as_string(LOG_PATH);
		if (log_text.length == 0) {
			status_label.text = "No log file at " + LOG_PATH + " (enable debug/file_logging/enable_file_logging).";
			return;
		}
		var out = FileAccess.open(EXPORT_PATH, FileAccess.WRITE);
		if (out == null) {
			status_label.text = "Could not write " + EXPORT_PATH + " (error " + FileAccess.get_open_error() + ").";
			return;
		}
		out.store_string(log_text);
		out.flush();
		out.close();
		status_label.text = "Exported " + log_text.length + " bytes to " + EXPORT_PATH
			+ "\nOn iOS, open the app's Documents folder in Files to copy it out.";
		log_preview.text = log_text.substr(log_text.length > 1600 ? log_text.length - 1600 : 0);
	}

	@:async function settle():Int {
		await(get_tree().create_timer(0.01).timeout);
		var texture = await(AssetLibrary.loadAsync("ci://icon.png"));
		var loaded = texture != null;
		asset_loaded = loaded;
		GD.print('haxe-example await result=' + (loaded ? "loaded" : "null"));
		if (status_label != null) {
			status_label.text = "AssetLibrary loaded ci://icon.png: " + (loaded ? "yes" : "no")
				+ "\nExported log: " + EXPORT_PATH;
		}
		if (smoke_test) {
			_run_smoke_test();
		}
		return loaded ? 1 : 0;
	}
}
