# Changelog

All notable changes to Platformer are listed here. Versions follow the tags
on the [releases page](https://github.com/HilthonTT/platformer.c/releases).

## [Unreleased]

### Added

- The game pauses when its window loses focus.
- The restart key also works from the pause menu, the results and game
  over, for another try at a medal without going through the menu.
- Down on the level select reaches a short last row from every column.

### Changed

- A jump that only just clips the corner of a block overhead slips round it
  instead of stopping dead. Coin boxes are still hit from their edges.

### Fixed

- Jumping off a ladder works while up is held, instead of grabbing the
  ladder again at once. The same press no longer also pushes off a wall
  beside the ladder.
- The Stone King's key can no longer be lost, which left a level with no
  way out: leaping into a pit, it starts over at home, and it drops its
  key even in a level that is full of objects.
- Flame jets and breaking shots far off the screen are no longer heard.
- A damaged line in a ghost file no longer garbles the line after it, and
  long ghosts load faster.
- Level files saved with a byte order mark, as some Windows editors do,
  are read instead of being turned away with "unknown header key".
- A quick tap of jump while the game holds still on a stomp or a hit is no
  longer lost.

## [1.2.0] - 2026-12-10

### Added

- Five new enemies. Diver birds (`d`) hover, cry out when you pass below,
  and swoop at where you stood. Fish (`p`) leap out of the water now and
  then. Wall crawlers (`a`) creep round floors, walls and ceilings and
  cannot be stomped. Snowballs (`s`) grow and speed up as they roll; a big
  one shrinks back when stomped. Mimics (`Q`) pose as coin boxes, bite when
  bumped and hop after you; stomping one lets out its coin. Sugar Rush,
  Assembly Line, Sky Garden and Glacier Pass each have some, and the editor
  has them all.
- Emotes, from Kenney's Emotes Pack: enemies show a bubble when they spot
  you, charge, sleep, are dazed or laugh at you, and the player reacts to
  gems, keys, hearts, secrets, hits and big stomp combos, grows bored when
  left standing and then dozes off.
- Enemy pages on the website: an index of every enemy and a page for each,
  with a clip of it drawn by the game, what it does and how to beat it.
  `make enemy-pages` writes them.
- Switch blocks: red blocks (`[`) start solid and blue blocks (`]`) start
  open. A lever swaps them for good each time you touch it, and a button
  swaps them for five seconds, ticking as the time runs out, so you have
  to race across before they swap back. A block that closes on you pushes
  you out. In a level without switch blocks, levers and buttons are still
  only scenery.
- Fake walls (`%`): they look like ground, but you can walk through them.
  Finding one reveals the whole hidden room behind it, and objects drawn
  inside one are hidden with it.
- Secret exits (`E`): a hidden door that finishes the level and unlocks the
  bonus level named by the level's new `secret:` header. The level select
  marks levels whose secret exit you found, and shows bonus levels after
  the rest. Sky Garden hides one, which leads to the first bonus level,
  Candy Vault.
- A boss, the Stone King (`K`): it wakes when you come near and leaps at
  you, and each landing sends a shockwave both ways along the floor.
  After its last leap it is dazed and can be stomped; three stomps beat
  it, and it leaps more often and faster after each. It drops a key when
  beaten. A health bar shows during the fight, and it starts over if you
  die.
- Two new levels: Switchback, a factory built around levers, buttons and
  switch blocks, and King's Hall, where the Stone King guards the way out.
- Wall slides and wall jumps: hold toward a wall while falling to slide
  down it, and jump to push off. Wall jumps alternate between walls until
  you land, so shafts can be climbed but a single wall cannot.
- Stomp combos: each enemy stomped before landing doubles the points
  (100, 200, 400, up to 16 times), with a rising sound and a combo popup.
- Turrets (`T` in level files): they turn to face you and, when you are
  in range along their row with nothing in the way, glow for half a second
  and fire a slow shot. Jump it, outrun it, or stomp it for a bounce that
  counts in a combo; turrets can be stomped too. Old Keep, Assembly Line,
  Furnace Works and Shadow Spire have them.
- Five more enemies. Red walkers (`R`) charge when they see you along
  their row, but stop at ledges. Ghosts (`G`) drift after you through
  walls, but freeze and hide their faces while you look at them. Pumpkins
  (`J`) sit still like the farm's other pumpkins until you come near, then
  light up and roll at you, off ledges too. Flame jets (`F`) sputter, then
  shoot a flame two tiles high, in turns. Icicles (`v`) shake when you pass
  below, fall and shatter, and grow back a few seconds later. All of them
  are in the editor's palette and in the built-in levels: icicles in Frost
  Climb and Glacier Pass, pumpkins in Pumpkin Patch, flame jets in
  Assembly Line and Furnace Works, ghosts in Old Keep and Shadow Spire,
  and red walkers in Dune Hop, Sugar Rush and Cactus Canyon.
- Pumpkin Patch has a tunnel through its big mesa, a faster way past it
  than the climb over the top, with a pumpkin waiting inside.
- More scenery in the sparser levels: cacti and bones in the desert, pines
  and snowmen in the snow, flags, lanterns and shrubs in the castle, and
  chimney walls and pipework in Chimney Rise. The map casts soft shadows
  on the back layer's ground, so it stands out in front of it.
- A 13th level, Chimney Rise, built around wall jumps and stomp combos.
- Medals: every level has a par time, and finishing within it earns gold,
  within one and a half times it silver, and within twice it bronze. The
  level select shows the medal for your best time and the time for gold,
  and the level-complete screen shows the run's medal. Custom levels get
  medals with a `par:` line in their header.
- Stomps and hits hold the game still for a split second so they land, and
  the player squashes on landing from a fall.
- Play in the browser: `make web` builds the game with Emscripten, and the
  website serves it at `/play/`. Settings, progress, ghosts and your own
  levels are kept in the browser's storage, and level files can be dropped
  on the page or pasted with Ctrl+V.
- `make level-tours` records a GIF of every built-in level, from start to
  door, into `docs/levels/`. The README shows them under Levels.

### Fixed

- The level tours are now played, not drawn along a route: a bot presses
  the buttons in the real game, so the player runs, jumps, wall jumps and
  rides platforms as in play instead of floating or passing through walls,
  and it only keeps runs where the player is never hurt.
- Candy Vault could not be finished: the block tower before the exit was
  too tall to jump, and the hidden room in its base is a dead end. A
  spring in front of it now bounces you onto the top. The test that checks
  every level can be finished no longer lets the player pass through
  walls, which is why it missed this.
- Decoration in the built-in levels that looked wrong has been moved or
  removed. Pulleys no longer stand on the ground. Pipes no longer stop in
  mid-air, and every waterfall pours from something. Props are no longer
  hidden behind platforms or "?" boxes, or squeezed under ceilings, and
  thin columns of back ground no longer stick up on their own. New tests
  check pipes, waterfalls and hidden props.
- Factory props: a brace is now one corner piece (`0` leans on a column
  to its left, `A` on one to its right), and the outflow (`D`) is one
  tile. Levels you made that use `0`, `A` or `D` in the factory theme may
  need those props placed again.
- The candy theme's "Cake slices" prop (`G`) drew pieces of ground. It is
  now an iced cake, two tiles wide.
- The sky and the far hills no longer show a thin dark line at some
  camera positions.
- Stomping one enemy no longer counts another one under your feet in the
  same moment as a hit from the side.

## [1.1.0] - 2026-12-01

### Added

- Undo and redo in the level editor: Ctrl+Z, and Ctrl+Y or Ctrl+Shift+Z.
  A paint stroke, a resize or a theme change is one step.
- Every level has a back layer of scenery behind the map: hills and
  mesas, trees, waterfalls, castle towers, factory gantries and pipes, and
  props from the farm, food and industrial sets. The sky has a nearer row
  of hills and drifting clouds, ground has depth shading, and blocks join
  into framed walls.
- New enemies: the big walker takes two stomps, the hopper bounces along,
  and the crusher drops on you when you pass below.
- Heart boxes, mushroom caps to stand on, levers and buttons.
- The back layer in level files (after a second `---`) and in the editor:
  Tab switches layers, and each theme has its own props to place.
- The HUD and the level-complete screen use pixel digits, and the heart
  just lost flickers at half.

### Fixed

- Saved progress for the built-in levels no longer depends on their exact
  text, so a later update to a level keeps your records and does not lock
  the levels after it. Progress from 1.0.0 carries over.
- Closing the window with unsaved changes in the editor now warns first;
  closing again quits.
- Playtests from the editor no longer save records or ghosts.
- With no key bound to Pause, Esc pauses, so a level can always be left.
- Letting go of the mouse over a button no longer clicks it unless the
  press started there too.
- Dropping or pasting a level that is already in My levels no longer saves
  another copy.
- A level title of only spaces is no longer accepted, titles lose spaces
  at either end, and Esc cancels renaming.
- On Windows, saving replaces the old file in one step, so a crash cannot
  leave no save at all.

## [1.0.0] - 2026-11-30

The first release.

### Added

- 12 levels across seven worlds: grassland, desert, snow, farm, candy,
  factory and castle, each with three hidden gems and checkpoints.
- Running, variable-height jumps, ladders, swimming, springs, moving
  platforms, keys and locked gates, coin boxes, and enemies to stomp or
  avoid.
- A level select showing each level's gems, best time, score, times
  finished and fewest deaths.
- A ghost of your best run to race against.
- Optional lives: three per level, then Game Over.
- My levels: your own levels in a levels folder, opened by dropping a file
  on the window or pasting level text with Ctrl+V.
- A level editor with playtesting, for new levels or copies of built-in
  ones.
- Keyboard, mouse and gamepad controls, rebindable for keys and buttons,
  with on-screen prompts that follow the bindings. Any connected controller
  works.
- Settings for volume, background music, character (five astronauts),
  lives, the ghost, fullscreen, the timer and screen shake, saved between
  runs, and a way to reset progress.
- Background music and sound effects.
- Prebuilt binaries for Windows, Linux and macOS, built by GitHub Actions.

[Unreleased]: https://github.com/HilthonTT/platformer.c/compare/v1.2.0...HEAD
[1.2.0]: https://github.com/HilthonTT/platformer.c/compare/v1.1.0...v1.2.0
[1.1.0]: https://github.com/HilthonTT/platformer.c/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/HilthonTT/platformer.c/releases/tag/v1.0.0
