extends SceneTree

const Game := preload("res://game.gd")

func _initialize() -> void:
	run.call_deferred()

func expect(condition: bool, message: String) -> bool:
	if not condition:
		push_error(message)
		quit(1)
	return condition

func press(key: Key) -> void:
	var event := InputEventKey.new()
	event.keycode = key
	event.physical_keycode = key
	event.pressed = true
	root.push_input(event)
	event = event.duplicate() as InputEventKey
	event.pressed = false
	root.push_input(event)

func action(game: Game, label: String) -> bool:
	for control in game.menu.rows.get_children():
		if control is Button and control.text == label:
			control.pressed.emit()
			return true
	return expect(false, "Missing menu action: " + label)

func check_options(game: Game, locale: String) -> bool:
	if not action(game, "Options"):
		return false
	game.movement_choice.select(1)
	game.movement_choice.item_selected.emit(1)
	var target := "ar" if locale != "ar" else "en"
	var choice := Game.LANGUAGES.find(target)
	game.language_choice.select(choice)
	game.language_choice.item_selected.emit(choice)
	var stored := game.preferences.read(Game.GAME_ID, {"controls": "", "language": ""})
	if not expect(game.controls == "ad" and stored.controls == "ad" and stored.language == target
			and game.is_layout_rtl() == (target == "ar") and not game.board.is_layout_rtl(),
			"Options persist and the menu mirrors independently of the board"):
		return false
	game.language_choice.select(0)
	game.language_choice.item_selected.emit(0)
	press(KEY_ESCAPE)
	return expect(game.screen == Game.Screen.PAUSED and TranslationServer.get_locale() == locale,
		"Returning from options preserves the paused game and system language")

func run() -> void:
	var game: Game = load("res://main.tscn").instantiate()
	root.add_child(game)
	game.set_physics_process(false)
	var locale := TranslationServer.get_locale()
	var starts := {"en": "Start", "de": "Starten", "ru": "Начать", "ar": "ابدأ", "he": "התחלה"}
	if not expect(game.screen == Game.Screen.TITLE and game.menu_primary.has_focus()
			and game.menu_primary.tr("Start") == starts[locale]
			and game.is_layout_rtl() == (locale in ["ar", "he"]), "Translated, focused title menu"):
		return

	for profile in [Vector2i(390, 844), Vector2i(768, 1024), Vector2i(1366, 768)]:
		root.size = profile
		await process_frame
		await process_frame
		var field := game.board.field()
		if not expect(field.size.x > 300 and field.size.y > 300 and game.menu.card.size.x < profile.x
				and game.menu.card.size.y < profile.y, "Board and menu fit at %s" % str(profile)):
			return

	if not action(game, "High scores") or not expect(game.screen == Game.Screen.HIGH_SCORES
			and game.score_table.read(Game.GAME_ID).is_empty(), "The title can open an empty leaderboard"):
		return
	press(KEY_ESCAPE)
	press(KEY_ENTER)
	if not expect(game.screen == Game.Screen.PLAYING and game.simulation.holding_orb()
			and game.simulation.lives() == 3, "Start waits for the first serve"):
		return

	var original: Vector2 = game.simulation.frame().held_position
	game.simulation.advance(0.2, -1, -1)
	if not expect(game.simulation.frame().held_position.x < original.x,
			"The paddle and held orb move together"):
		return
	game.simulation.advance(0.2, 1, -1)
	press(KEY_SPACE)
	for tick in 160:
		if game.simulation.score() > 0:
			break
		game._physics_process(1.0 / 60.0)
	if not expect(game.simulation.score() >= 100, "A served orb destroys a circuit brick and scores"):
		return

	press(KEY_ESCAPE)
	var paused_frame := game.simulation.frame()
	game._physics_process(0.25)
	if not expect(game.screen == Game.Screen.PAUSED and game.simulation.frame().orbs == paused_frame.orbs,
			"Pause freezes the playfield"):
		return
	if not check_options(game, locale):
		return
	press(KEY_ESCAPE)
	if not expect(game.screen == Game.Screen.PLAYING and game.simulation.frame().orbs == paused_frame.orbs,
			"Resume continues the same round"):
		return

	for tick in 4800:
		if game.screen == Game.Screen.FINISHED:
			break
		if game.simulation.holding_orb():
			game.simulation.serve()
		var orbs: PackedVector2Array = game.simulation.frame().orbs
		if not orbs.is_empty():
			game.pointer = 0.0 if orbs[0].x > 360.0 else 720.0
		game._physics_process(1.0 / 60.0)
	if not expect(game.screen == Game.Screen.FINISHED and game.name_input.has_focus()
			and game.save_score_button.disabled, "Running out of lives opens the name prompt"):
		return
	var finished_score := game.simulation.score()
	game.name_input.text = "أمل Levi"
	game.name_input.text_changed.emit(game.name_input.text)
	press(KEY_ENTER)
	var scores: Variant = game.score_table.read(Game.GAME_ID)
	if not expect(game.screen == Game.Screen.HIGH_SCORES and scores is Array and scores.size() == 1
			and scores[0].name == "أمل Levi" and scores[0].score == finished_score
			and game.score_table.read("blocks").is_empty(),
			"Named scores go to Breaker's own shared-library leaderboard"):
		return

	press(KEY_ENTER)
	if not expect(game.screen == Game.Screen.PLAYING and game.simulation.score() == 0
			and game.simulation.stage() == 1 and game.simulation.lives() == 3,
			"Play again resets the run"):
		return
	for dark in [false, true]:
		game.art.set_dark(dark)
		if not expect(game.art.textures.size() == 31 and game.art.textures["power-brownout"] != null
				and game.art.spark_frame(0.04) == "brick-break-1", "Both palettes and the break animation load"):
			return
	print("Plainroot Breaker smoke passed (%s)." % locale)
	quit()
