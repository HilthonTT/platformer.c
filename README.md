# platformer.c

A 2D pixel-art platformer written in C11 with [raylib](https://www.raylib.com/).

![Playing through the first level](docs/gameplay.gif)

- 15 built-in levels across seven worlds: grassland, desert, snow, farm, candy, factory and castle, plus a bonus level behind a secret exit.
- Run, jump (hold for a higher jump), slide down walls and wall-jump up shafts, climb ladders, swim, and bounce on springs, enemies and moving platforms.
- Enemies to stomp (walkers, bats, red walkers that charge, ghosts that only move while you look away, pumpkins that roll at you, diver birds that swoop, fish that leap out of the water, snowballs that grow as they roll, and mimics posing as coin boxes) or avoid (spiky walkers, spike balls, wall crawlers, flame jets and falling icicles), turrets that fire slow shots you can jump or stomp, plus spikes and bottomless pits. Stomps in a row without landing double the points each time: 100, 200, 400, up to 1600.
- A boss, the Stone King, who leaps at you and sends shockwaves along the floor. Stomp it while it is dazed, three times.
- Levers and buttons that swap red and blue switch blocks: for good, or for five seconds to race across.
- Speech-bubble emotes: enemies show when they spot you, sleep or are dazed, and the player reacts to gems, keys, secrets and hits, and dozes off when left alone.
- Coins, coin boxes, food, hearts, and keys that open locked gates.
- Fake walls that hide secret rooms, and secret exits that unlock bonus levels.
- Three hidden gems in every level, checkpoints, and a level select that shows the gems you have found and your best time and score.
- A gold, silver or bronze medal for your best time on every level: gold within the level's par time, silver within one and a half times it, bronze within twice it.
- Menus with mouse, keyboard or gamepad, and on-screen button prompts that switch between keyboard and gamepad.
- Settings for volume, character (five astronauts), fullscreen, the timer and screen shake, saved between runs.
- Custom levels: they are plain text files you can write in any editor.
- All the art and sound is built into the program, so it is a single file to run.

| Climbing in Frost Climb                    | Sky Garden                               |
| ------------------------------------------ | ---------------------------------------- |
| ![Climbing ladders](docs/ladders.gif)      | ![Sky Garden](docs/screenshot.png)       |

| Main menu                   | Level select                           |
| --------------------------- | -------------------------------------- |
| ![Main menu](docs/menu.png) | ![Level select](docs/level_select.png) |

| Settings                         | Level complete                             |
| -------------------------------- | ------------------------------------------ |
| ![Settings](docs/settings.png)   | ![Level complete](docs/level_complete.png) |

## Levels

Each level from start to door, recorded with `make level-tours` (see [Screenshots and GIFs](#screenshots-and-gifs)). Spoilers: they show the way through.

<details>
<summary>Show all 15 levels and the bonus level</summary>

| 1. First Steps (grassland) | 2. Dune Hop (desert) |
| --- | --- |
| ![First Steps](docs/levels/01-first-steps.gif) | ![Dune Hop](docs/levels/02-dune-hop.gif) |

| 3. Frost Climb (snow) | 4. Pumpkin Patch (farm) |
| --- | --- |
| ![Frost Climb](docs/levels/03-frost-climb.gif) | ![Pumpkin Patch](docs/levels/04-pumpkin-patch.gif) |

| 5. Sugar Rush (candy) | 6. Assembly Line (factory) |
| --- | --- |
| ![Sugar Rush](docs/levels/05-sugar-rush.gif) | ![Assembly Line](docs/levels/06-assembly-line.gif) |

| 7. Old Keep (castle) | 8. Sky Garden (grassland) |
| --- | --- |
| ![Old Keep](docs/levels/07-old-keep.gif) | ![Sky Garden](docs/levels/08-sky-garden.gif) |

| 9. Cactus Canyon (desert) | 10. Glacier Pass (snow) |
| --- | --- |
| ![Cactus Canyon](docs/levels/09-cactus-canyon.gif) | ![Glacier Pass](docs/levels/10-glacier-pass.gif) |

| 11. Furnace Works (factory) | 12. Shadow Spire (castle) |
| --- | --- |
| ![Furnace Works](docs/levels/11-furnace-works.gif) | ![Shadow Spire](docs/levels/12-shadow-spire.gif) |

| 13. Chimney Rise (factory) | 14. Switchback (factory) |
| --- | --- |
| ![Chimney Rise](docs/levels/13-chimney-rise.gif) | ![Switchback](docs/levels/14-switchback.gif) |

| 15. King's Hall (castle) | Bonus: Candy Vault (candy) |
| --- | --- |
| ![King's Hall](docs/levels/15-kings-hall.gif) | ![Candy Vault](docs/levels/bonus-candy-vault.gif) |

</details>

## Download

[Play it in your browser](https://hilthontt.github.io/platformer.c/play/), nothing to install. Your settings, progress, ghosts and own levels are kept in the browser.

Prebuilt binaries for Windows (x86_64), Linux (x86_64) and macOS (Apple Silicon) are on the [releases page](https://github.com/HilthonTT/platformer.c/releases/latest). Unpack the archive and run `platformer` (`platformer.exe` on Windows). It needs nothing else: the art, sound and levels are built into the program, and it changes nothing on your system except its data folder (see [Playing](#playing)), which holds your settings, progress, ghosts and own levels.

The binaries are built by GitHub Actions from the release tag and are not code-signed, so Windows SmartScreen and macOS Gatekeeper warn the first time you run them. Each release lists SHA-256 checksums, and `gh attestation verify <file> --repo HilthonTT/platformer.c` checks that a file came from this repository's build.

## Requirements

- A C11 compiler (GCC or Clang; on Windows, MinGW-w64)
- GNU Make, `curl` and `tar`
- [raylib](https://www.raylib.com/) 5.5. If `pkg-config` finds an installed raylib it is used; otherwise `make` downloads and builds raylib into `build/deps/`. On Debian/Ubuntu that needs the X11 and OpenGL headers:

  ```sh
  sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
  ```

- Optional: `clang-format` to format the code

## Building

```sh
make                  # debug build -> build/debug/platformer
make BUILD=release    # optimized build -> build/release/platformer
make BUILD=sanitize   # ASan + UBSan build
make run              # build and run
make test             # build and run the unit tests
make web              # browser build -> build/release-web/platformer.html
```

`make web` needs [Emscripten](https://emscripten.org/docs/getting_started/downloads.html)'s `emcc` on the `PATH`. Browsers will not run it from a `file://` URL, so serve the folder, for example with `python3 -m http.server -d build/release-web`, and open `platformer.html`. In the browser there is no Quit, Ctrl+V pastes a level through the browser's paste event, and Fullscreen fills the screen with the page.

Use `CC=clang` or `CC=gcc` to pick a compiler and `WERROR=1` to treat warnings as errors. Run `make clean` after switching compilers; `make distclean` also removes the downloaded raylib.

On Windows, build from an [MSYS2](https://www.msys2.org/) MINGW64 shell with `pacman -S make mingw-w64-x86_64-gcc` installed. A MinGW-w64 compiler is detected automatically, and the build goes to `build/<mode>-windows/platformer.exe`.

## Playing

```sh
make run                                    # open the main menu
./build/debug/platformer 3                  # start at level 3
./build/debug/platformer my-level.txt       # play a custom level
```

Reach the door at the end of each level. Finishing a level unlocks the next one. You have three hearts; you lose one when an enemy or spikes hit you, and all of them if you fall off the map. Touch a checkpoint flag to restart from it instead of from the beginning.

| Keyboard                   | Gamepad          | Action                                  |
| -------------------------- | ---------------- | --------------------------------------- |
| arrows / `A` `D`           | d-pad / stick    | run                                     |
| `Space` / `Z`              | A                | jump (hold to jump higher), wall jump, swim |
| up / down, `W` / `S`       | d-pad / stick    | climb ladders (jump to get off); down drops through ledges |
| `Esc` / `P`                | Start            | pause                                   |
| `R`                        | Back             | restart the level, also from the pause and results screens |
| `F11` / `Alt+Enter`        |                  | toggle fullscreen                       |

The controls can be changed under Settings. Menus work with the mouse, the arrow keys and `Enter`, or a gamepad. The game pauses when its window loses focus.

Progress and settings are saved in `~/.local/share/platformer` on Linux (or `$XDG_DATA_HOME/platformer`), `~/Library/Application Support/platformer` on macOS, and `%APPDATA%\platformer` on Windows.

## Custom levels

A level is a text file: a short header, a `---` line, then the map with one character per tile. The built-in levels in [`levels/`](levels) are in the same format and are good examples. The screen shows 15 rows, so a map should be at least 15 rows tall.

```text
title: My Level
theme: grass
par: 30
---
                        $
                       ===
  P     o o o    ?           w     D
#####################   ############
```

`theme` is one of `grass`, `sand`, `snow`, `farm`, `candy`, `factory` or `castle`. `par` is optional: the time in whole seconds that earns a gold medal. Without it the level has no medals. `secret` is optional too: the file name, without `.txt`, of the built-in bonus level that the level's secret exit unlocks. Bonus levels are the built-in levels whose file names start with `bonus-`.

| Character | Meaning                | Character | Meaning                                  |
| --------- | ---------------------- | --------- | ---------------------------------------- |
| `#`       | ground                 | `P`       | player start (exactly one)               |
| `B`       | block                  | `D`       | exit door (at least one)                 |
| `=`       | one-way platform       | `c`       | checkpoint                               |
| `H`       | ladder                 | `o`       | coin                                     |
| `^`       | spikes                 | `$`       | gem (up to 8)                            |
| `~`       | water                  | `+`       | heart                                    |
| `?`       | coin box               | `k`       | key                                      |
| `L`       | locked block (needs a key) | `f`   | food                                     |
| `!`       | stops moving platforms and spike balls (invisible) | `S` | spring           |
| `M`       | moving platform, left and right (3 tiles wide) | `w` | walker (can be stomped)  |
| `V`       | moving platform, up and down   | `x`       | spiky walker (cannot be stomped) |
| `*`       | decoration             | `b`       | bat (can be stomped)                     |
| space `.` | empty                  | `g`       | spike ball, moves up and down            |
| `m`       | mushroom cap (one-way) | `W`       | big walker (takes two stomps)            |
| `&`       | heart box              | `h`       | hopper (can be stomped)                  |
|           |                        | `C`       | crusher: drops when you pass below, can be stood on |
|           |                        | `l`       | lever: swaps the switch blocks each time you touch it |
|           |                        | `u`       | button: swaps the switch blocks for five seconds |
|           |                        | `T`       | turret: faces you, glows, then fires along its row; stomp it or its shots |
|           |                        | `R`       | red walker: charges when it sees you along its row (can be stomped) |
|           |                        | `G`       | ghost: drifts after you through walls, but freezes while you face it (can be stomped) |
|           |                        | `J`       | pumpkin: wakes when you come near and rolls at you (can be stomped) |
|           |                        | `F`       | flame jet: a floor vent that shoots a flame two tiles high now and then |
|           |                        | `v`       | icicle: hangs under a ceiling, falls when you pass below, grows back |
|           |                        | `d`       | diver bird: hovers, cries out, then swoops at you below it (can be stomped) |
|           |                        | `p`       | fish: leaps out of the water now and then (can be stomped) |
|           |                        | `a`       | wall crawler: creeps over floors, walls and ceilings (cannot be stomped) |
|           |                        | `s`       | snowball: rolls along growing; a big one takes two stomps |
|           |                        | `Q`       | mimic: looks like a coin box, bites when bumped, then hops after you |
| `[`       | red switch block, solid until swapped | `E` | secret exit: a hidden door that also unlocks the bonus level named by `secret` |
| `]`       | blue switch block, open until swapped | `K` | boss: the Stone King, who drops a key when beaten |
| `%`       | fake wall: looks like ground, can be walked through; objects drawn in or next to it are hidden in it | | |

Moving platforms and spike balls turn around at walls and at `!`. A jump rises about 3 tiles and clears gaps of about 4 tiles. Holding toward a wall while falling slides down it, and jumping then pushes off. A wall jump has to push off the opposite wall to the last one until the player lands, so a shaft up to about 4 tiles wide can be climbed but a single wall cannot: next to one wall, a jump and a wall jump reach about 6 tiles.

Levers and buttons swap every switch block in the level: a lever for good, a button for five seconds, after which they swap back. Without switch blocks in the level they are only scenery. Fill a hidden room with fake wall, not just its entrance, so it cannot be seen until it is found.

### Back layer

A second `---` line after the map starts an optional back layer, the same size as the map, with scenery drawn behind it. Nothing in it can be touched.

| Character | Scenery                 | Character      | Scenery                               |
| --------- | ----------------------- | -------------- | ------------------------------------- |
| `#`       | back ground, darker     | `@` `%`        | leaves, leaf clump                    |
| `I` `i`   | tree trunk, thin trunk  | `-`            | branch                                |
| `p`       | pipe                    | `j`            | chain                                 |
| `Z`       | waterfall               | `X`            | crate                                 |
| `<` `>`   | sign pointing left, right | `n` `F`      | notice board, fence                   |
| `*`       | decoration              | `,` `;`        | sprout, tall grass                    |
| `t` `y`   | pine, cactus            | `r` `q`        | red mushroom, tan mushroom            |
| `e` `v`   | snowman, bones          |                |                                       |
| `1` to `9`, `0`, `A` to `E`, `G` | props of several tiles, each theme its own: the editor lists them by name | | |

Scenery should make sense where it is. The tests check the first four rules:

- Nothing floats. Scenery stands on the map's ground, on back ground or on a crate, or hangs from a pipe or a beam.
- Pipes don't stop in the air. Each end runs into ground, a wall, a prop such as an outflow, or the edge of the map.
- Waterfalls pour from something, such as a lip of back ground, and land in water or on ground.
- Small scenery is not hidden behind the map. A cactus, sign or post placed behind a platform, crate, coin or "?" box can't be seen.
- Nothing is squeezed under a ceiling. Leave room above a prop for its full height.
- Hooks, chains and pulleys hang from a beam or a ceiling. They never stand on the ground.
- Braces fill the corner between a column and the beam it holds up: `0` leans on a column to its left and `A` on one to its right.

## Project layout

```text
src/            the game itself, plain C with no raylib: level parsing,
                physics and rules, saved progress and settings
src/frontend/   everything that uses raylib: drawing, sound, input, menus
src/main.c      window, main loop and command line
levels/         the built-in levels, embedded into the program at build time
assets/         sprite sheets, UI images and sounds, also embedded
tests/          unit tests for everything under src/ except the frontend
tools/          the capture tool and scripts that record docs/, and the
                level tours recorder
web/            the page and browser glue for the web build
docs/           the screenshots and GIFs in this README
```

`make test` checks the physics and rules, and that every built-in level parses, has keys for its locks, and has its door and gems within jumping reach.

## Screenshots and GIFs

Everything in [`docs/`](docs) is recorded by the game itself:

```sh
make media
```

This builds a capture version of the game (`make CAPTURE=1`) and runs each script in [`tools/media/`](tools/media) through it. A script presses keys on given frames at a fixed 30 frames a second and saves screenshots and GIFs, so the recordings come out the same every time. It needs a display, and raylib built by `make` rather than a system copy, since it uses the GIF encoder in raylib's sources.

`make enemy-pages` writes the website's enemy pages into [`site/enemies/`](site/enemies): an index, and a page for each enemy with a clip of it drawn by the game, what it does and how to beat it. The text and the scenes are in [`tools/enemy_pages.c`](tools/enemy_pages.c); run it again after adding or changing an enemy.

`make level-tours` records a GIF of each built-in level into [`docs/levels/`](docs/levels). A bot ([`tools/autoplay.c`](tools/autoplay.c)) plays each level by pressing buttons in the real game, so physics, enemies and the camera all behave as in play, and it only keeps runs where the player is never hurt. A map of the level guides it from hop to hop, keeping track of the switch blocks and the key; it climbs shafts with wall jumps, fetches the key and fights the boss, and backs up to try another way when stuck. The tool says if it finds no way through. Run it again after changing a level, then look over the GIF for scenery that looks wrong.

`make social-preview` renders the repository's social preview image, `docs/social_preview.png`, from a scene in the first level.

## Credits

All art and the recorded sound effects are by [Kenney](https://kenney.nl), released under CC0: Pixel Platformer and its Blocks, Farm, Food and Industrial expansions, UI Pack: RPG Expansion, Input Prompts Pixel 1-Bit, Interface Sounds, UI SFX Set, RPG Audio and Sci-Fi Sounds. See the `LICENSE.txt` files in [`assets/`](assets).

The background music is ["Jungle-ish beat for video games"](https://pixabay.com/music/video-games-jungle-ish-beat-for-video-games-314073/) by [IHateTuesdays](https://pixabay.com/users/ihatetuesdays-39387169/), used under the [Pixabay Content License](https://pixabay.com/service/license-summary/).

## License

The code is under the [MIT License](LICENSE).
