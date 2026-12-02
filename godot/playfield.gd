extends Control

const Art := preload("res://art.gd")
const SERVE_HINT_SPACE := 32.0

var simulation: BreakerSimulation
var art: Art
var outline := Color.WHITE

func field() -> Rect2:
	var extent := simulation.board_size()
	var available := Vector2(size.x, maxf(0.0, size.y - SERVE_HINT_SPACE))
	var scale_factor := minf(available.x / extent.x, available.y / extent.y)
	var pixels := extent * scale_factor
	return Rect2((available - pixels) / 2.0, pixels)

func board_x(position: Vector2) -> float:
	var bounds := field()
	if not bounds.has_point(position) or bounds.size.x <= 0.0:
		return -1.0
	return (position.x - bounds.position.x) * simulation.board_size().x / bounds.size.x

func _draw() -> void:
	if art == null or art.textures.is_empty():
		return
	var bounds := field()
	var extent := simulation.board_size()
	var scale_factor := bounds.size.x / extent.x
	if scale_factor <= 0.0:
		return
	draw_set_transform(bounds.position, 0.0, Vector2.ONE * scale_factor / 2.0)
	draw_texture_rect(art.textures["board-cell"], Rect2(Vector2.ZERO, extent * 2.0), true)
	draw_set_transform(bounds.position, 0.0, Vector2.ONE * scale_factor)
	draw_rect(Rect2(Vector2.ZERO, extent), outline, false, 1.0)

	var frame := simulation.frame()
	for brick: Vector3 in frame.bricks:
		var sprite := "brick-anchor" if brick.z < 0.0 else "brick-%dhp" % int(brick.z)
		var position := Vector2(brick.x, brick.y)
		draw_texture_rect(art.textures[sprite], Rect2(position, art.size(sprite)), false)
	for spark: Vector3 in frame.sparks:
		var sprite := art.spark_frame(spark.z)
		if not sprite.is_empty():
			_centered(sprite, Vector2(spark.x, spark.y))
	for pickup: Dictionary in frame.drops:
		if pickup.position.y < extent.y:
			_centered(pickup.sprite, pickup.position)
	if frame.rail:
		_rail(float(frame.rail_y), extent.x)
	var paddle: Rect2 = frame.paddle
	var paddle_sprite := "paddle-wide" if paddle.size.x > art.size("paddle").x else "paddle"
	draw_texture_rect(art.textures[paddle_sprite], paddle, false)
	for orb: Vector2 in frame.orbs:
		if orb.y < extent.y:
			_centered("ball", orb)
	if frame.has_held_orb:
		var point: Vector2 = frame.held_position
		var aim: Vector2 = frame.aim
		draw_dashed_line(point + aim * 16.0, point + aim * 94.0, outline, 2.0, 8.0)
		_centered("ball", point)

func _centered(sprite: String, position: Vector2) -> void:
	var extent := art.size(sprite)
	draw_texture_rect(art.textures[sprite], Rect2(position - extent / 2.0, extent), false)

func _rail(y: float, width: float) -> void:
	const SPRITE := "effect-ground-rail"
	var dimensions := art.size(SPRITE)
	var segments := ceili(width / dimensions.x)
	var segment_width := width / segments
	for index in segments:
		var rect := Rect2(index * segment_width, y - dimensions.y / 2, segment_width, dimensions.y)
		draw_texture_rect(art.textures[SPRITE], rect, false)
