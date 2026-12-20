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
- Five tricks in the air (indy, melon, method, 180, 360), with a bail when you land mid-trick.
- An animation preview mode.

Still to come: the 60-second timer and three attempts, scoring and judges, a HUD, sound, a title
screen and high scores. See [specification.md](specification.md) for the design and the
engineering notes.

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
| Animation preview | Start | Enter |
| Quit | Select | Right Shift or Quote |

Tricks are credited when you land. Landing while one is still playing is a bail.

## Building

The project builds with CMake inside the
[Zeal Development Environment](https://github.com/zoul0813/zeal-dev-environment) (ZDE), which
supplies SDCC, Zeal 8-bit OS, the Video Board SDK and the Zeal Game Dev Kit. Python 3 with Pillow
is used by the asset tools.

```sh
export ZDE_USE=podman ZDE_PATH=$HOME/zeal-dev-environment   # or docker
$ZDE_PATH/zde cmake
```

This produces `bin/skateboardsummer.bin` plus the two asset files it loads at startup,
`bin/scene.zsc` and `bin/skater.zfr`. The game looks for them in the current directory, then in
`h:/bin/` (the emulator's host folder).

## Running

In the [Zeal Native Emulator](https://github.com/Zeal8bit/Zeal-NativeEmulator), with an OS image
that has the host filesystem enabled (the default `default.img` does):

```sh
zeal-native -r ~/.zeal8bit/roms/default.img -u bin/skateboardsummer.bin -m bin/skateboardsummer.map -H .
```

On real hardware, copy `skateboardsummer.bin`, `scene.zsc` and `skater.zfr` into one directory on
the TF card and run the binary from there.

## Layout

| Path | Contents |
| --- | --- |
| `src/` | The game: `main.c`, `rider.c` (physics and tricks), `skater.c` (DMA frame streaming), `scene.c` (tile layers), `preview.c`, `dma.c`, `assets.c` |
| `assets/skater/` | The skater's 48x48 animation frames, as used by the build |
| `assets/skater_src/` | The frames as generated, before fitting |
| `assets/sky/` | Alternative skies |
| `assets/background.png`, `assets/pipe.png` | The two scene layers, drawn by `tools/make_scene.py` |
| `tools/` | Asset pipeline: `make_scene.py`, `assets2zeal.py`, `fit_frames.py` |

## Credits

The skater and the sunset sky were generated with [PixelLab](https://www.pixellab.ai/) and
cleaned up for the game.

## License

BSD 3-Clause. See [LICENSE](LICENSE).
