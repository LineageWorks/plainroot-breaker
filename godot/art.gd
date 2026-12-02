extends RefCounted

const ASSETS := "res://assets/"

var manifest: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(ASSETS + "assets.json"))
var progression: Dictionary = JSON.parse_string(
	FileAccess.get_file_as_string(ASSETS + String(manifest.pickupProgression)))
var textures: Dictionary[String, Texture2D] = {}

func set_dark(dark: bool) -> void:
	var folder := ASSETS + ("dark/" if dark else "light/") + "png-2x/"
	for key: String in manifest.sprites:
		if key == "power-dampener":
			continue
		textures[key] = load(folder + key + ".png")

func size(sprite: String) -> Vector2:
	var dimensions: Dictionary = manifest.sprites[sprite]
	return Vector2(dimensions.width, dimensions.height)

func spark_frame(seconds: float) -> String:
	var remaining := seconds * 1000.0
	for frame: Dictionary in manifest.breakAnimation:
		if remaining < float(frame.durationMs):
			return frame.sprite
		remaining -= float(frame.durationMs)
	return ""
