# Skateboard Summer
## 2D Skateboarding game for Zeal 8-bit System

It is a skateboard summer, and that means spending time on the 
half-pipe, rocketing down the tube, and more tricks than you
ever knew possible.

## Zeal 8-bit Video mode
Uses 320x240 video mode with 8-bit palette (in RGB565 mode).  In that mode there are 256 tiles at 16x16 pixels, 2 layers, and 128 sprites that use those tiles.  All on screen art uses that 256 tile mode, including the hardware sprites.  On layer 1 and sprites use palette entry 0 for transparency.  Sprites can be one tile, or 1 tile wide by 2 tiles tall, and can be placed pixel accurate.  Sprites have X and Y mirroring.  Both layers have a virtual 80x40 tilemap and can be scrolled independently.  See also https://zeal8bit.com/docs/zvb/en/foreword/

## Game play modes

1. half pipe (MVP)
2. drainage pipe / tube (later milestone, downhill wall-riding in a storm drain)

## MVP: half pipe

Arcade style, one player, side view (as in California Games). 3 attempts of 60 seconds each, with judges' scores after each attempt and a high score table at the end.

### Gameplay
- The skater rides back and forth along a U-shaped pipe profile. Position is a single value along the curve; physics is 1D plus airtime, in fixed-point integer math with a lookup table for the profile.
- Pump on the transitions to gain speed. Exit speed at the lip sets air height.
- Five tricks: 3 grabs (A + direction) and 2 spins, 180 and 360 (Y + left/right).
- Score = trick base value x height x combo multiplier. Repeating a trick scores less. A bail resets the combo.
- A landing is judged by the board angle against the slope. A bad landing is a bail with a short tumble animation.

### Controls
SNES controller on port 1 is the primary input, with the keyboard as an alternative. Both are read through ZGDK `input_read()`, which maps the keyboard onto SNES buttons.

| Action | SNES | Keyboard |
| --- | --- | --- |
| Push / lean | D-pad left/right | Left/Right |
| Pump | B | Z or Space |
| Grab tricks (with a direction) | A | X |
| Spins | Y | A |
| Pause | Start | Enter |
| Quit | Select | R Shift or Quote |

The button assignment is a first proposal and is easy to change.

### Large skater (up to 48x48) via DMA frame streaming
- The skater is 48x48 px = 3x3 tiles = 9 tiles = 2304 bytes per frame (8-bit tiles are 256 bytes).
- Sprites are 1 tile or 1x2 tiles, so each skater is 3 columns, each a 16x32 sprite plus a 16x16 sprite (6 sprites).
- All animation frames live in RAM pages allocated from the OS (`palloc`), outside VRAM, as a frame table. Each game frame, the needed frame is DMAed (Video Board DMA, `zvb_dma.h`) into a reserved block of 9 tiles.
- Frame pages: 7 frames fit in a 16 KB page (7 x 2304 = 16128 bytes), so a frame never crosses a page and is always one DMA transfer. Each page is mapped with `pmap` at 0x8000 only while it is filled (page 0 holds the OS, page 1 the program at 0x4000, and page 3 the stack), then the original mapping is restored with `map`. The DMA reads by physical address (`zvb_dma_virt_to_phys`), so the pages need not stay mapped. `pfree` releases them on exit. The program's code and data must stay below 0x8000.
- Double buffering: two reserved 9-tile blocks (18 of the 256 tiles). During the frame, DMA fills the hidden block while the other is displayed. At vblank, the sprites' tile indices swap to the new block and the next frame's DMA targets the block just freed.
- DMA cost (measured in zeal-headless at 10 MHz, reading from OS-allocated pages): one 2304-byte transfer takes about 10.3k cycles, roughly 1.0 ms or 6% of a 60 Hz frame (about 4.5 cycles per byte). The Z80 is halted during the transfer, and an LDIR copy would be about 48k cycles. Splitting it into 9 transfers of 256 bytes cost about 28.5k cycles, because each C descriptor setup is about 1.9k cycles, so use few descriptors or build them once. The 60 fps loop kept its timing (167.7k cycles per frame).
- Keyboard: ZGDK's notes say DMA chunks of 64 bytes or more lost key releases in the emulator. A single 2304-byte transfer lost none in a short press/release test, but it is worth retesting on real hardware.
- Hardware cannot rotate, so spins and tumbles use pre-rotated frames in the table. Flip flags mirror each 16 px tile separately, so a mirrored skater also needs its column order reversed.
- Budget: 15 pages (105 frames, 235 KB) fit, so about 100 frames.

### Frame file pipeline
- The 48x48 frames are PNGs with a transparent background in `assets/skater/`, sorted by name (`pump_000.png` and so on). `tools/frames2zeal.py` converts them at build time into `bin/skater.zfr` (frame table, 8-byte header `ZFR1`, count, columns, rows, then frames in the column-by-column tile layout) and a 256-color palette embedded in the program. Palette index 0 is the transparent backdrop, so transparent pixels become 0, and at most 255 colors may be used across all frames. It also accepts a GIF or a strip image.
- At startup the program opens `skater.zfr` in the current directory, then `h:/bin/skater.zfr`, and `argv[1]` overrides both. It reads the file page by page into `palloc` pages through the 0x8000 window. A missing or invalid file prints an error and exits.
- Art: the skater is generated with PixelLab (character "Skater", id `8b227ac4-9efa-48e0-8570-a1fd869728c8`, side view, 2 directions, 48x48, at most 24 colors). The left-facing skater is the east art flipped by the hardware. The current frames are the 8-frame "pump" animation (version B, pixminimax: a crouch held for five frames, then a rise), 19 colors, and the build output matches the source PNGs pixel for pixel in the emulator. Keep new animations on this same character so the look stays consistent, and generate them 1 direction (east) at a time to save credits.
- The figure fills only about 24x38 of the 48x48 frame, so air tricks (grabs, spins) should ask for a larger, wider pose.
- `tools/make_test_gif.py` generates a 105-frame numbered test animation, to exercise the full 15-page table. Pass it a path outside `assets/skater/`.

### Risks to prototype first
- Done: 105 frames read from a real file into 15 OS-allocated pages, streamed by DMA into double-buffered tiles and swapped at vblank, including a mirrored (left-facing) skater and transparent sprite corners. Screenshots from 14 points through the cycle, including the last pages, decoded to the right frame. Quitting frees the pages: the OS relaunch allocated all 105 frames again.
- Measured: the 242 KB load took about 100k cycles through the emulator's host filesystem. That says nothing about a TF card or ROM disk, so the load time is still open for real storage.
- Still open: confirm on real hardware that VRAM writes during the active display do not disturb the picture. The emulator showed no tearing or corruption.

## Build and test

CMake with the Zeal Dev Environment (ZDE), which builds in a container with SDCC 4.4.0 using ZDE's own copies of Zeal-8-bit-OS, Zeal-VideoBoard-SDK and zeal-game-dev-kit. `gif2zeal` and `tiled2zeal` come from `Zeal-VideoBoard-SDK/tools` through the `gif2zeal()` and `tiled2zeal()` CMake helpers. Run these from WSL in this folder:

```sh
export ZDE_USE=podman ZDE_PATH=$HOME/zeal-dev-environment
$ZDE_PATH/zde cmake                    # configure on the first run, then build; outputs bin/skateboardsummer.bin
zeal-native -r ~/.zeal8bit/roms/default.img -u bin/skateboardsummer.bin -m bin/skateboardsummer.map -H .
```

Use `default.img` as the ROM: it mounts the host folder as drive `h:`. `os_with_romdisk.img` does not (its OS is built without `CONFIG_ENABLE_EMULATION_HOSTFS`), so opening `h:/...` fails there with error 6. With `-H .` the frame file is found at `h:/bin/skater.zfr`.

`zeal-headless --console` takes the same arguments and scripts the test with `press`, `run`, `rb` and `screenshot`.

WSL's own SDCC is 4.5.0, which differs from the other environments, so build through `zde cmake` rather than the host `cmake`.
