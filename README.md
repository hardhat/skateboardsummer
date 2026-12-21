# Skateboard Summer

A half-pipe skateboarding game for the [Zeal 8-bit Computer](https://zeal8bit.com/) with the
Zeal Video Board, in the spirit of the skating events in *California Games*.

![Skateboard Summer: a method air over the lip at sunset](docs/screenshot-2x.png)

It is a summer of skating: drop in, pump the transitions for speed, fly off the coping and land
grabs and spins before the clock runs out.

## Status

Work in progress. What runs today:

- A 320x240 sunset half-pipe scene on two tile layers.
- A 48x48 skater animated from a frame table in RAM and streamed to video memory by DMA, double
  buffered, so the frame count is not limited by tile memory.
- Riding physics along the pipe surface: gravity, pumping, launching off the lip, flight and landing.
- Five tricks in the air (indy, melon, method, 180, 360) collected into per-air combos, and three
  ways to bail: landing mid-trick, landing fakie after an odd number of 180s, and slamming the wall.
- Three 60-second attempts, scoring (trick value x air x combo, repeats worth less), judges after
  each attempt, a HUD, a title screen, pause, and a high score table saved to `h:/skate.hsc`.
- Surf-rock background music: two original ZMT tracker songs written by `tools/make_music.py`,
  "HANG TEN" on the title and "PIPE DREAM" for the runs, loaded from files and played by a
  small pattern pool that decodes each section from the song bytes just before it plays.
- An animation preview mode.

Still to come: three more songs (the plan is five, about 60 s each), one-shot sound effects, lip
tricks, feel tuning with a real controller, and real hardware verification. See
[specification.md](specification.md) for the design and the engineering notes.

## Controls

An SNES controller on port 1, or the keyboard.

| Action | SNES | Keyboard |
| --- | --- | --- |
| Push along the flat, lean in the air | D-pad Left / Right | Left / Right |
| Pump (on a transition) | B | Z or Space |
| Indy grab (in the air) | A | X |
| Melon grab | A + Left or Right | X + Left or Right |
| Method air | A + Up | X + Up |
| Spin 180 | Y | A |
| Spin 360 | Y + Up or Down | A + Up or Down |
| Start an attempt; pause; resume | Start | Enter |
| Animation preview (at the title or paused) | B | Z or Space |
| Abandon the run back to the title | Select | Right Shift or Quote |
| Quit the program (at the title) | Select | Right Shift or Quote |

## Landing tricks

Tricks count when you land with their animation finished, and a bad landing is a bail that loses
the air's tricks. The HUD popup names the reason: `BAIL`, `FAKIE!` or `SLAM!`.

- **Finish before touchdown.** A grab takes about 0.4 s and a spin longer, so press shortly after
  takeoff, not near the peak. Higher airs give more room.
- **Spins must complete.** A 180 leaves you facing the way you came, so one 180 always lands
  backwards: that is a `FAKIE!`. Land spins in full turns - two 180s, or one 360 (Y + Up). This
  means a grab plus a single 180 cannot be landed; the combo that sticks is grab + 360 (X and A +
  Up). Each completed spin flips the skater sprite, so you can watch the facing.
- **Land on the curve, not the wall.** In the air the d-pad leans you; lean back toward the lip you
  launched from and you hit the steep wall high up, a `SLAM!`. A light lean to the far side puts
  you on the transition, which is clean.
- **Build the air first.** Pump (B) just as the board reaches a transition, before the lip; more
  speed means more height, and the height bonus multiplies everything you land.

Score is `trick value x (1 + height/32)` for each trick, times the number of different tricks in
the air (up to 4); repeating a trick within one attempt scores half of the previous.

## Building

The project builds with CMake inside the
[Zeal Development Environment](https://github.com/zoul0813/zeal-dev-environment) (ZDE), which
supplies SDCC, Zeal 8-bit OS, the Video Board SDK and the Zeal Game Dev Kit. Python 3 with Pillow
is used by the asset tools.

```sh
export ZDE_USE=podman ZDE_PATH=$HOME/zeal-dev-environment   # or docker
$ZDE_PATH/zde cmake
```

This produces `bin/sksum.bin` plus the files it loads: `bin/scene.zsc` and `bin/skater.zfr` at
startup, and the two music modules `bin/title.zmt` and `bin/play.zmt` when the game switches
between the title song and the run song. The game looks for them in the current directory, then
in `h:/bin/` (the emulator's host folder).

## Running

In the [Zeal Native Emulator](https://github.com/Zeal8bit/Zeal-NativeEmulator), with an OS image
that has the host filesystem enabled (the default `default.img` does):

```sh
zeal-native -r ~/.zeal8bit/roms/default.img -u bin/sksum.bin -m bin/sksum.map -H .
```

On real hardware, copy `sksum.bin`, `scene.zsc`, `skater.zfr`, `title.zmt` and `play.zmt` into one
directory on the TF card and run the binary from there.

## Layout

| Path | Contents |
| --- | --- |
| `src/` | The game: `main.c`, `game.c` (screens and run flow), `rider.c` (physics and tricks), `score.c`, `hud.c`, `music.c` (ZMT playback), `skater.c` (DMA frame streaming), `scene.c` (tile layers), `preview.c`, `dma.c`, `assets.c` |
| `assets/skater/` | The skater's 48x48 animation frames, as used by the build |
| `assets/skater_src/` | The frames as generated, before fitting |
| `assets/sky/` | Alternative skies |
| `assets/background.png`, `assets/pipe.png` | The two scene layers, drawn by `tools/make_scene.py` |
| `assets/play.zmt`, `assets/title.zmt` | The two songs, written by `tools/make_music.py`; the build also places them in `bin/` for the game to load |
| `tools/` | Asset pipeline: `make_scene.py`, `assets2zeal.py`, `make_font.py`, `make_music.py`, `fit_frames.py` |

## Credits

The skater and the sunset sky were generated with [PixelLab](https://www.pixellab.ai/) and
cleaned up for the game.

## License

BSD 3-Clause. See [LICENSE](LICENSE).
