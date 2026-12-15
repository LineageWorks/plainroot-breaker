# Plainroot Breaker

Plainroot Breaker is a standalone circuit-themed brick breaker for Linux
and Wayland. The C++ simulation owns the playfield rules. Godot hosts the
playfield, menus, and export.

From the Plainroot Games workspace, with the sibling Plainroot API built:

```sh
just run-breaker
just test-breaker
just stage-breaker
.stage/usr/bin/plainroot-breaker
```

Move the paddle with the arrow keys, the pointer, or a touch drag. Serve
with Space, a click, or a tap. The aim indicator shows the serve angle.
Rebound angles depend on where the ball hits the paddle. Escape pauses or
resumes the game. Options is available from the title and pause menus and
saves the A/D or arrow-key choice and the language.

Clear the breakable bricks to advance through eight circuit layouts. Bricks
award 100, 225, or 400 points based on their original durability. Anchors
reflect the ball. The run starts with three lives and ends when the last
life is lost or all stages are cleared. Stage changes and unprotected life
loss clear the current pickup effects. Enter a name at the end of the run to
save your score to the game's top ten through `plainroot-game-scores`.

The v3 pack supplies the light and dark sprites, break animation, and
[drop progression](godot/assets/plainroot-breaker-pickup-progression-v3.json).
Featured pickups are assigned to separate breakable bricks. Weighted
drops respect the stage unlocks and power-down caps. A weighted draw
selects an eligible rank first, then a pickup in that rank. The
library `plainroot-godot` supplies Plainroot theme tokens and preferences.
The artwork follows the active light or dark mode.

The game includes English, German, Italian, Russian, Arabic, and Hebrew. Set
`PLAINROOT_LOCALE` to override the System default language for a launch.
Use `just --set fullscreen true run-breaker` to start fullscreen.

## License

The software is licensed under the [GNU General Public License](LICENSE),
version 3 or any later version (`GPL-3.0-or-later`).
Original Plainroot artwork is credited to Lineage Works under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
