extends ColorRect

const ScoreRows := preload("res://plainroot_score_rows.gd")

var card: PanelContainer
var rows: VBoxContainer
var scroll: ScrollContainer

func _ready() -> void:
	color = Color(0, 0, 0, 0.48)
	var center := CenterContainer.new()
	add_child(center)
	center.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	card = PanelContainer.new()
	center.add_child(card)
	scroll = ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.follow_focus = true
	scroll.get_v_scroll_bar().focus_mode = FOCUS_ALL
	card.add_child(scroll)
	rows = VBoxContainer.new()
	rows.add_theme_constant_override(&"separation", 8)
	rows.size_flags_horizontal = SIZE_EXPAND_FILL
	scroll.add_child(rows)
	resized.connect(_fit_card)
	rows.minimum_size_changed.connect(_fit_card)
	theme_changed.connect(_update_theme)
	_fit_card()

func clear() -> void:
	for child in rows.get_children():
		rows.remove_child(child)
		child.queue_free()
	scroll.scroll_vertical = 0

func message(text: String, font_size: int = 16) -> Label:
	var label := Label.new()
	label.text = text
	label.add_theme_font_size_override(&"font_size", font_size)
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	rows.add_child(label)
	return label

func heading(text: String) -> void:
	message(text, 26).horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER

func action(text: String, callback: Callable, filled: bool = false) -> Button:
	var button := Button.new()
	button.text = text
	button.custom_minimum_size.y = 44
	if filled:
		button.theme_type_variation = &"FilledButton"
	button.pressed.connect(callback)
	rows.add_child(button)
	return button

func choice(caption: String, values: Array[String], selected: int) -> OptionButton:
	message(caption)
	var field := OptionButton.new()
	field.accessibility_name = tr(caption)
	field.custom_minimum_size.y = 44
	field.fit_to_longest_item = false
	field.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	for value in values:
		field.add_item(value)
	field.select(selected)
	rows.add_child(field)
	field.get_popup().theme = theme
	return field

func player_name() -> LineEdit:
	message("Player name")
	var field := LineEdit.new()
	field.accessibility_name = tr("Player name")
	field.max_length = 24
	field.keep_editing_on_text_submit = true
	field.custom_minimum_size.y = 44
	field.text_direction = TEXT_DIRECTION_AUTO
	rows.add_child(field)
	return field

func show_scores(entries: Array) -> void:
	var table := ScoreRows.new()
	rows.add_child(table)
	table.show_scores(entries)

func _fit_card() -> void:
	if rows == null:
		return
	card.custom_minimum_size.x = clampf(size.x - 32.0, 0.0, 364.0)
	var padding := card.get_theme_stylebox(&"panel").get_minimum_size().y
	var available := maxf(0.0, size.y - 32.0 - padding)
	scroll.custom_minimum_size.y = minf(rows.get_combined_minimum_size().y, available)

func _update_theme() -> void:
	_fit_card()
	for child in rows.get_children():
		if child is OptionButton:
			child.get_popup().theme = theme
