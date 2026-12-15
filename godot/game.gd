extends Control

const Art := preload("res://art.gd")
const Playfield := preload("res://playfield.gd")
const GameMenu := preload("res://menu.gd")
const GameTheme := preload("res://game_theme.gd")
const GAME_ID := "breaker"
const LANGUAGES := ["system", "en", "de", "it", "ru", "ar", "he"]
const KEY_SCHEMES := [[KEY_LEFT, KEY_RIGHT], [KEY_A, KEY_D]]

enum Screen { TITLE, PLAYING, PAUSED, OPTIONS, FINISHED, HIGH_SCORES }

var simulation := BreakerSimulation.new()
var art := Art.new()
var preferences := PlainrootGamePreferences.new()
var score_table := PlainrootScoreTable.new()
var theme_source := PlainrootTheme.new()
var screen := Screen.TITLE
var options_origin := Screen.TITLE
var controls := "arrows"
var language := "system"
var system_locale := ""
var portal_dark := true
var pointer := -1.0
var round_id := ""
var scores_from_round := false
var scores_notice := ""

var margin: MarginContainer
var board: Playfield
var menu: GameMenu
var menu_primary: Button
var pause_button: Button
var stage_label: Label
var score_label: Label
var lives_label: Label
var stage_name: Label
var serve_label: Label
var movement_choice: OptionButton
var language_choice: OptionButton
var save_status: Label
var name_input: LineEdit
var save_score_button: Button
var score_feedback: Label

func _ready() -> void:
	system_locale = TranslationServer.get_locale()
	var stored := preferences.read(GAME_ID, {"controls": "arrows", "language": "system"})
	controls = "ad" if stored.controls == "ad" else "arrows"
	language = stored.language if stored.language in LANGUAGES else "system"
	_apply_language()
	layout_direction = LAYOUT_DIRECTION_LOCALE
	_build_view()

	theme_source.follow_system_theme()
	portal_dark = _portal_prefers_dark()
	_apply_theme()
	var poll := Timer.new()
	poll.wait_time = 0.25
	poll.timeout.connect(_check_theme)
	add_child(poll)
	poll.start()
	get_window().focus_exited.connect(_pause)
	_show(Screen.TITLE)

func _build_view() -> void:
	margin = MarginContainer.new()
	add_child(margin)
	margin.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
	var content := VBoxContainer.new()
	content.add_theme_constant_override(&"separation", 8)
	margin.add_child(content)
	var header := HBoxContainer.new()
	header.add_theme_constant_override(&"separation", 8)
	content.add_child(header)
	var title := _label("Plainroot Breaker", 24)
	title.size_flags_horizontal = SIZE_EXPAND_FILL
	header.add_child(title)
	pause_button = Button.new()
	pause_button.text = "Pause"
	pause_button.custom_minimum_size.y = 44
	pause_button.pressed.connect(_pause)
	header.add_child(pause_button)

	var card := PanelContainer.new()
	content.add_child(card)
	var stats := HBoxContainer.new()
	stats.add_theme_constant_override(&"separation", 8)
	card.add_child(stats)
	score_label = _stat(stats)
	stage_label = _stat(stats)
	lives_label = _stat(stats)
	stage_name = _label("", 18)
	stage_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	content.add_child(stage_name)

	board = Playfield.new()
	board.simulation = simulation
	board.art = art
	board.layout_direction = LAYOUT_DIRECTION_LTR
	board.size_flags_vertical = SIZE_EXPAND_FILL
	board.texture_repeat = TEXTURE_REPEAT_ENABLED
	board.resized.connect(board.queue_redraw)
	board.mouse_exited.connect(func() -> void: pointer = -1.0)
	board.gui_input.connect(_on_board_input)
	content.add_child(board)
	serve_label = _label("", 16)
	serve_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	serve_label.custom_minimum_size.y = 24
	serve_label.mouse_filter = MOUSE_FILTER_IGNORE
	board.add_child(serve_label)
	board.resized.connect(_position_serve_hint)

	menu = GameMenu.new()
	add_child(menu)
	menu.set_anchors_and_offsets_preset(PRESET_FULL_RECT)

func _label(text: String, font_size: int) -> Label:
	var label := Label.new()
	label.text = text
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.add_theme_font_size_override(&"font_size", font_size)
	return label

func _stat(parent: HBoxContainer) -> Label:
	var label := _label("", 16)
	label.size_flags_horizontal = SIZE_EXPAND_FILL
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	parent.add_child(label)
	return label

func _position_serve_hint() -> void:
	serve_label.position = Vector2(0.0, board.field().end.y + 8)
	serve_label.size.x = board.size.x

func _portal_prefers_dark() -> bool:
	return not DisplayServer.is_dark_mode_supported() or DisplayServer.is_dark_mode()

func _check_theme() -> void:
	var dark := _portal_prefers_dark()
	if theme_source.dispatch_system_theme() or dark != portal_dark:
		portal_dark = dark
		_apply_theme()

func _apply_theme() -> void:
	var tokens := theme_source.get_system_tokens(portal_dark)
	var styles := GameTheme.new()
	styles.apply(tokens)
	theme = styles
	menu.theme = styles
	RenderingServer.set_default_clear_color(tokens.surface)
	art.set_dark(tokens.dark)
	board.outline = tokens.outline
	for edge in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + edge, roundi(tokens.space_3))
	if DisplayServer.has_feature(DisplayServer.FEATURE_ICON):
		DisplayServer.window_set_icon(art.textures["launcher"].get_image())
	board.queue_redraw()

func _show(next: Screen) -> void:
	screen = next
	menu.visible = screen != Screen.PLAYING
	pause_button.visible = not menu.visible
	menu.clear()
	menu_primary = null
	match screen:
		Screen.TITLE:
			menu.heading("Plainroot Breaker")
			menu.message("Break the circuit bricks and clear all eight stages.")
			_hints()
			menu_primary = menu.action("Start", _start, true)
			menu.action("Options", _open_options)
			menu.action("High scores", func() -> void: _open_scores(false))
			menu.action("Exit", get_tree().quit)
		Screen.PAUSED:
			menu.heading("Paused")
			_hints()
			menu_primary = menu.action("Resume", _resume, true)
			menu.action("Options", _open_options)
			menu.action("Exit", get_tree().quit)
		Screen.OPTIONS:
			_show_options()
		Screen.FINISHED:
			_show_score_prompt()
		Screen.HIGH_SCORES:
			_show_high_scores()
	if menu_primary != null:
		menu_primary.grab_focus()
	_refresh_hud()

func _hints() -> void:
	menu.message("Move with A and D or point at the board." if controls == "ad"
		else "Move with the arrow keys or point at the board.")
	menu.message("Space or click to serve")

func _start() -> void:
	simulation.reset(randi())
	round_id = Crypto.new().generate_random_bytes(16).hex_encode()
	pointer = -1.0
	_show(Screen.PLAYING)

func _resume() -> void:
	pointer = -1.0
	_show(Screen.PLAYING)

func _pause() -> void:
	if screen == Screen.PLAYING:
		_show(Screen.PAUSED)

func _open_options() -> void:
	options_origin = screen
	_show(Screen.OPTIONS)

func _show_options() -> void:
	menu.heading("Options")
	movement_choice = menu.choice("Movement keys", ["Arrow keys", "A / D"], int(controls == "ad"))
	movement_choice.item_selected.connect(_change_controls)
	language_choice = menu.choice("Language",
		["System default", "English", "Deutsch", "Italiano", "Русский", "العربية", "עברית"],
		LANGUAGES.find(language))
	language_choice.item_selected.connect(_change_language)
	save_status = menu.message("Unable to save options.")
	save_status.hide()
	menu.action("Back", func() -> void: _show(options_origin))
	movement_choice.grab_focus()

func _change_controls(index: int) -> void:
	var next := "ad" if index == 1 else "arrows"
	if preferences.write(GAME_ID, {"controls": next, "language": language}):
		controls = next
		save_status.hide()
	else:
		movement_choice.select(int(controls == "ad"))
		save_status.show()

func _change_language(index: int) -> void:
	var next: String = LANGUAGES[index]
	if preferences.write(GAME_ID, {"controls": controls, "language": next}):
		language = next
		_apply_language()
		_show(Screen.OPTIONS)
		language_choice.grab_focus()
	else:
		language_choice.select(LANGUAGES.find(language))
		save_status.show()

func _apply_language() -> void:
	TranslationServer.set_locale(system_locale if language == "system" else language)

func _show_score_prompt() -> void:
	menu.heading("Circuit cleared" if simulation.status() == BreakerSimulation.WON else "Game over")
	var final_score := menu.message(tr("Final score: %s") % _number(simulation.score()))
	final_score.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
	name_input = menu.player_name()
	score_feedback = menu.message("")
	score_feedback.hide()
	save_score_button = menu.action("Save score", _save_score, true)
	save_score_button.disabled = true
	name_input.text_changed.connect(func(value: String) -> void:
		save_score_button.disabled = value.strip_edges().is_empty()
		score_feedback.hide()
	)
	name_input.text_submitted.connect(func(_text: String) -> void: _save_score())
	_round_actions()
	name_input.grab_focus()

func _save_score() -> void:
	if screen != Screen.FINISHED or name_input.text.strip_edges().is_empty():
		return
	match score_table.submit(GAME_ID, name_input.text, simulation.score(), round_id):
		PlainrootScoreTable.SAVED:
			_open_scores(true)
		PlainrootScoreTable.BELOW_CUTOFF:
			_open_scores(true, "This score did not make the top 10.")
		PlainrootScoreTable.INVALID_NAME:
			_score_error("Enter a valid player name.")
			name_input.grab_focus()
		_:
			_score_error("Unable to save the score.")

func _score_error(message: String) -> void:
	score_feedback.text = message
	score_feedback.show()

func _open_scores(from_round: bool, notice: String = "") -> void:
	scores_from_round = from_round
	scores_notice = notice
	_show(Screen.HIGH_SCORES)

func _show_high_scores() -> void:
	menu.heading("High scores")
	if not scores_notice.is_empty():
		menu.message(scores_notice)
	var entries: Variant = score_table.read(GAME_ID)
	if entries == null:
		menu.message("Unable to load scores.")
	elif entries.is_empty():
		menu.message("No scores yet.")
	else:
		menu.show_scores(entries)
	if scores_from_round:
		_round_actions(true)
	else:
		menu_primary = menu.action("Back", func() -> void: _show(Screen.TITLE), true)

func _round_actions(primary: bool = false) -> void:
	var replay := menu.action("Play again", _start, primary)
	menu.action("Main menu", func() -> void: _show(Screen.TITLE))
	if primary:
		menu_primary = replay

func _physics_process(delta: float) -> void:
	if screen != Screen.PLAYING:
		return
	var keys: Array = KEY_SCHEMES[int(controls == "ad")]
	var move := int(Input.is_physical_key_pressed(keys[1])) - int(Input.is_physical_key_pressed(keys[0]))
	if move != 0:
		pointer = -1.0
	simulation.advance(delta, move, pointer)
	if simulation.status() in [BreakerSimulation.LOST, BreakerSimulation.WON]:
		_show(Screen.FINISHED)
	else:
		_refresh_hud()

func _on_board_input(event: InputEvent) -> void:
	if screen != Screen.PLAYING:
		return
	if event is InputEventMouseMotion or event is InputEventScreenDrag:
		pointer = board.board_x(event.position)
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		pointer = board.board_x(event.position)
		if pointer >= 0.0:
			simulation.serve()
			board.accept_event()
	elif event is InputEventScreenTouch and event.pressed:
		pointer = board.board_x(event.position)
		if pointer >= 0.0:
			simulation.serve()
			board.accept_event()

func _unhandled_key_input(event: InputEvent) -> void:
	if not event is InputEventKey or not event.pressed or event.echo:
		return
	var key: Key = event.physical_keycode if event.physical_keycode != KEY_NONE else event.keycode
	if key == KEY_ESCAPE:
		match screen:
			Screen.PLAYING: _pause()
			Screen.PAUSED: _resume()
			Screen.OPTIONS: _show(options_origin)
			Screen.HIGH_SCORES: _show(Screen.TITLE)
			_: return
	elif key == KEY_SPACE and screen == Screen.PLAYING:
		simulation.serve()
	else:
		return
	get_viewport().set_input_as_handled()

func _number(value: int) -> String:
	return TextServerManager.get_primary_interface().format_number(str(value), TranslationServer.get_locale())

func _refresh_hud() -> void:
	var stage := simulation.stage()
	score_label.text = tr("Score: %s") % _number(simulation.score())
	stage_label.text = tr("Stage: %s") % _number(stage)
	lives_label.text = tr("Lives: %s") % _number(simulation.lives())
	stage_name.text = art.progression.stages[stage - 1].name
	serve_label.text = "Space or click to serve" if screen == Screen.PLAYING and simulation.holding_orb() else ""
	board.queue_redraw()
