package;

import godot.Node;
import godot.Sprite2D;
import godot.Texture2D;
import hxgodot.AssetLibrary;

class AssetLibraryDemo extends Node {
	@:export var baseRoot:String = "user://media";
	@:export var patchRoot:String = "user://media_patch";
	@:export var bundledRoot:String = "res://bundled_media";
	@:export var textureSubdir:String = "textures";

	override function _ready():Void {
		var err = AssetLibrary.registerPaths("media", [patchRoot, baseRoot, bundledRoot], true);
		if (err != godot.GD.Error.OK) {
			godot.GD.push_error("Cannot register media://");
			return;
		}

		if (AssetLibrary.exists("media://config.json")) {
			trace("config: " + StringTools.trim(AssetLibrary.getText("media://config.json")));
		}

		loadAll().onComplete(function(count) trace("loaded " + count + " textures"));
	}

	@:async function loadAll():Int {
		var count = 0;
		for (file in ["hero.png", "enemy.png", "tile.png"]) {
			var path = "media://" + textureSubdir + "/" + file;
			var texture:Texture2D = await(AssetLibrary.loadAsync(path));
			if (texture == null) {
				godot.GD.push_warning("could not import " + path);
			} else {
				var sprite = new Sprite2D();
				sprite.texture = texture;
				add_child(sprite);
				count++;
			}
		}
		return count;
	}
}
