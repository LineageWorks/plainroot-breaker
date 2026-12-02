extends Theme

func apply(tokens: Dictionary) -> void:
	default_font_size = 16
	set_color(&"font_color", &"Label", tokens.on_surface)
	set_stylebox(&"panel", &"PanelContainer", surface(tokens.surface_container, 20, tokens.space_3))
	set_type_variation(&"FilledButton", &"Button")
	_button(&"Button", tokens.surface_container_high, tokens.on_surface, tokens)
	_button(&"FilledButton", tokens.primary, tokens.on_primary, tokens)
	_button(&"OptionButton", tokens.surface_container_high, tokens.on_surface, tokens)
	set_constant(&"modulate_arrow", &"OptionButton", 1)
	set_stylebox(&"panel", &"PopupMenu", surface(tokens.surface_container_high, 12, tokens.space_3))
	set_stylebox(&"hover", &"PopupMenu", surface(tokens.surface_container_high.lerp(tokens.on_surface, 0.08), 6, 0))
	set_color(&"font_color", &"PopupMenu", tokens.on_surface)
	set_color(&"font_hover_color", &"PopupMenu", tokens.on_surface)
	set_constant(&"scrollbar_h_separation", &"ScrollContainer", 8)

	var field := surface(tokens.surface_container_high, 8, tokens.space_3)
	field.set_border_width_all(1)
	field.border_color = tokens.outline
	var field_focus := surface(Color.TRANSPARENT, 8, 0)
	field_focus.set_border_width_all(2)
	field_focus.border_color = tokens.primary
	set_stylebox(&"normal", &"LineEdit", field)
	set_stylebox(&"focus", &"LineEdit", field_focus)
	set_color(&"font_color", &"LineEdit", tokens.on_surface)
	set_color(&"caret_color", &"LineEdit", tokens.on_surface)
	set_color(&"selection_color", &"LineEdit", tokens.primary)
	set_color(&"font_selected_color", &"LineEdit", tokens.on_primary)

func _button(kind: StringName, fill: Color, label: Color, tokens: Dictionary) -> void:
	var pressed := surface(fill.lerp(label, 0.12), 22, tokens.space_3)
	var states := {
		"normal": surface(fill, 22, tokens.space_3),
		"hover": surface(fill.lerp(label, 0.08), 22, tokens.space_3),
		"pressed": pressed,
		"hover_pressed": pressed,
		"disabled": surface(tokens.surface_container, 22, tokens.space_3),
	}
	for state: String in states:
		set_stylebox(state, kind, states[state])
		set_stylebox(state + "_mirrored", kind, states[state])
	var focus := surface(Color.TRANSPARENT, 22, 0)
	focus.border_color = tokens.on_primary if kind == &"FilledButton" else tokens.primary
	focus.set_border_width_all(2)
	set_stylebox(&"focus", kind, focus)
	for state in [&"font_color", &"font_hover_color", &"font_pressed_color", &"font_focus_color",
			&"font_hover_pressed_color"]:
		set_color(state, kind, label)
	set_color(&"font_disabled_color", kind, tokens.on_surface.lerp(tokens.surface_container, 0.62))

func surface(fill: Color, radius: int, padding: float) -> StyleBoxFlat:
	var style := StyleBoxFlat.new()
	style.bg_color = fill
	style.set_corner_radius_all(radius)
	style.content_margin_left = padding
	style.content_margin_top = padding
	style.content_margin_right = padding
	style.content_margin_bottom = padding
	return style
