extends Node


@export var base_root: String = "user://media"
@export var patch_root: String = "user://media_patch"
@export var bundled_root: String = "res://bundled_media"
@export var texture_subdir: String = "textures"

func _ready() -> void:
	var err := AssetLibrary.register_paths("media",
			PackedStringArray([patch_root, base_root, bundled_root]), true)
	if err != OK:
		push_error("Cannot register media:// (error %d)" % err)
		return

	if AssetLibrary.exists("media://config.json"):
		var parsed = JSON.parse_string(AssetLibrary.get_text("media://config.json"))
		print("config: ", parsed)

	_load_all()

func _load_all() -> void:
	var count := 0
	for file: String in ["hero.png", "enemy.png", "tile.png"]:
		var path := "media://" + texture_subdir + "/" + file
		var texture: Texture2D = await _load_asset(path)
		if texture == null:
			push_warning("could not import " + path)
		else:
			var sprite := Sprite2D.new()
			sprite.texture = texture
			add_child(sprite)
			count += 1
	print("loaded %d textures" % count)

func _load_asset(path: String) -> Resource:
	var cached := AssetLibrary.get_cached(path)
	if cached != null:
		return cached
	AssetLibrary.import_async(path)
	while true:
		var result: Array = await AssetLibrary.import_completed
		if result[0] == path:
			return result[1]
	return null
