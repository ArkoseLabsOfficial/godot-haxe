# AssetLibrary examples

The engine's `AssetLibrary` singleton maps custom `name://` prefixes to folders
on disk and imports their files at runtime. It is the OpenFL `AssetLibrary`
idea adapted to Godot's path/loader model:

- any registered prefix works anywhere a Godot path is accepted
  (`FileAccess`, `DirAccess`, `load()`/`ResourceLoader`, `.tscn` external
  resources, `Image.load`, ...);
- a prefix may map to **several folders searched in order**, so a patch folder
  can override files from a base folder; `res://` and `user://` roots are
  accepted and stay virtual, so packed roots work in exported games and remain
  separate from external roots;
- images and fonts are imported on demand into a `Texture2D`/`Font` and cached;
- `import_async`/`import_directory_async` do that work on a worker thread, and
  the import can be awaited (`await` in GDScript, `await(...)` in Haxe) instead
  of polling;
- the first import writes an `.import`-style record next to the converted
  resource under `user://asset_library` (configurable), keyed by the source's
  path, size and modification time, and checked against the resolved path, so
  a changed file or a different root is imported again;
- `res://directories/<name>/...` is a local preview folder: `name://...` loads
  from it when present (editor and editor-run games), while tool paths stay
  reported as `name://...`. Exported games exclude `res://directories/` and use
  registered roots.

## Preview folder

Place preview copies under `res://directories/<name>/`. In the editor and
editor-run games, `AssetLibrary.load("game://images/hero.png")` resolves to
`res://directories/game/images/hero.png` when that file exists, and paths
returned to editor tools (`AssetLibrary.resolve_path`, `localize_path`,
`FileDialog` selections, Quick Load and path properties) remain `game://...`.
`FileDialog.set_current_path("game://images/hero.png")` navigates to the preview
folder. Exported builds do not include `directories/`, so `game://...` resolves
only through the folders passed to `register_path`/`register_paths`.

## Multiple roots

`register_paths` maps one prefix to a list of folders. They are searched in the
given order and the first folder that contains the requested file wins; writes
go to the first writable root. `get_path` returns the first root, `get_base_paths`
returns them all.

```gdscript
AssetLibrary.register_paths("media",
        PackedStringArray(["user://media_patch", "user://media", "res://bundled_media"]),
        true)
```

## GDScript

```gdscript
extends Node

func _ready() -> void:
    # Patch folder first, then the base folder, then a bundled res:// root.
    AssetLibrary.register_paths("media",
            PackedStringArray(["user://media_patch", "/srv/game-assets", "res://bundled_media"]),
            true)

    # Raw files: regular APIs, no import needed.
    var config := JSON.parse_string(AssetLibrary.get_text("media://config.json"))
    var file := FileAccess.open("media://notes.txt", FileAccess.READ)

    # Load a specific file, awaiting its background import.
    var texture: Texture2D = await _load_asset("media://textures/hero.png")
    $Sprite2D.texture = texture

    # Regular loading resolves the prefix and imports on demand.
    var scene := load("media://scenes/main.tscn") as PackedScene
    if scene:
        add_child(scene.instantiate())

## Imports in the background and suspends until it is ready.
## `await AssetLibrary.import_completed` yields `[path, resource]`.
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
```

See [`AssetLibraryDemo.gd`](AssetLibraryDemo.gd).

## Haxe

`hxgodot.AssetLibrary` wraps the singleton; the regular `godot.*` bindings see
the prefix too. `await(...)` suspends the calling function until its argument
resolves, then resumes with the value — the same behaviour as GDScript's
`await`. It accepts a `hxgodot.Future<T>` or any Godot `Signal`:

```haxe
import hxgodot.AssetLibrary;
import godot.Texture2D;

AssetLibrary.registerPaths("media", ["user://media_patch", "user://media", "res://bundled_media"], true);

var text = AssetLibrary.getText("media://config.json");        // raw, no import

await(get_tree().create_timer(1.0).timeout);

var texture:Texture2D = await(AssetLibrary.loadAsync("media://textures/hero.png"));
$Sprite2D.texture = texture;
```

`await` also works inside `if`/`while`/`for` and inside `@:async` helpers that
return `hxgodot.Future<T>`:

```haxe
@:async function loadAll(paths:Array<String>):Int {
    var count = 0;
    for (path in paths) {
        var texture:Texture2D = await(AssetLibrary.loadAsync(path));
        if (texture != null) {
            var sprite = new godot.Sprite2D();
            sprite.texture = texture;
            add_child(sprite);
            count++;
        }
    }
    return count;
}

loadAll(["media://textures/hero.png"]).onComplete(function(n) trace("loaded " + n));
```

See [`AssetLibraryDemo.hx`](AssetLibraryDemo.hx).

## Notes

- Prefix names are case-sensitive and may contain letters, digits and `_`.
  `res`, `user`, `uid`, `pipe` and `libgodot` are reserved.
- `..` and absolute paths are clamped: a `name://` path can never resolve
  outside its registered folders.
- The cache is only an optimization. Delete it (`AssetLibrary.clear_cache()`)
  or point `set_cache_directory()` somewhere else at any time; sources are the
  single source of truth.
- `break`/`continue` cannot be used inside a loop that contains `await`; move
  the awaited value outside the loop or use a conditional (`if`). `switch` and
  `try`/`catch` around an `await` are rejected with a compile error rather than
  quietly producing wrong control flow.
