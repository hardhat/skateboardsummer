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
- The skater rides back and forth along a U-shaped pipe profile. Position is a single value along the curve, so the physics is 1D plus airtime, in fixed-point integer math with a lookup table for the profile (see "Half-pipe physics" below, which is built).
- Pump on the transitions to gain speed. Exit speed at the lip sets air height.
- Five tricks, all in the air: 3 grabs (A, with Up for a method, Left or Right for a melon, otherwise an indy) and 2 spins (Y for a 180, Y with Up or Down for a 360).
- Score = trick base value x height x combo multiplier. Repeating a trick scores less. A bail resets the combo.
- A landing is judged by the board angle against the slope. A bad landing is a bail with a short tumble animation.

### Controls
SNES controller on port 1 is the primary input, with the keyboard as an alternative. Both are read through ZGDK `input_read()`, which maps the keyboard onto SNES buttons (keyboard Z or Space for B; the keyboard letters B and A are not used).

| Action | SNES | Keyboard |
| --- | --- | --- |
| Push / lean | D-pad left/right | Left/Right |
| Pump | B | Z or Space |
| Indy grab (in the air) | A | X |
| Melon grab | A + Left or Right | X + Left or Right |
| Method air | A + Up | X + Up |
| Spin 180 | Y | A |
| Spin 360 | Y + Up or Down | A + Up or Down |
| Pause / confirm screen | Start | Enter |
| Animation preview (for now) | B on the title or pause screen | Z on the title or pause screen |
| Back to title (abandon run) | Select | R Shift or Quote |
| Quit (on the title screen) | Select | R Shift or Quote |

The button assignment is a first proposal and is easy to change.

### Large skater (up to 48x48) via DMA frame streaming
- The skater is 48x48 px = 3x3 tiles = 9 tiles = 2304 bytes per frame (8-bit tiles are 256 bytes).
- Sprites are 1 tile or 1x2 tiles, so each skater is 3 columns, each a 16x32 sprite plus a 16x16 sprite (6 sprites).
- All animation frames live in RAM pages allocated from the OS (`palloc`), outside VRAM, as a frame table. Each game frame, the needed frame is DMAed (Video Board DMA, `zvb_dma.h`) into a reserved block of 9 tiles.
- Frame pages: 7 frames fit in a 16 KB page (7 x 2304 = 16128 bytes), so a frame never crosses a page and is always one DMA transfer. The pages are never mapped into the program's address space: `palloc` returns the physical page number (physical address = index << 14), each frame is read from the file into a 2304-byte bounce buffer and DMAed (RAM to RAM, by physical address) into the page, and the frame DMA later reads from the same physical address. `pfree` releases the pages on exit.
- Memory map: because no page is ever remapped, the program may occupy 0x4000 up to the bounce buffer at 0xE000 (about 40 KB), with the stack above it growing down from 0xFFFF. Tested with a 21 KB binary whose data sat in the second page. The stack must stay in the last page: at the start of every syscall the kernel maps its own RAM over page 2 (0x8000 to 0xBFFF) while still using the caller's stack (`kernel/syscalls.asm`, "user's stack needs to be in the last page"), so moving the stack to 0xBFFF to free page 3 as a window would crash on the first syscall. The bounce buffer is an absolute `__at(0xE000)` array, which the linker does not check against the program, so the program must end below 0xE000 (`s__HEAP` in the map file).
- Double buffering: two reserved 9-tile blocks (18 of the 256 tiles). During the frame, DMA fills the hidden block while the other is displayed. At vblank, the sprites' tile indices swap to the new block and the next frame's DMA targets the block just freed.
- DMA cost (measured in zeal-headless at 10 MHz, reading from OS-allocated pages): one 2304-byte transfer takes about 10.3k cycles, roughly 1.0 ms or 6% of a 60 Hz frame (about 4.5 cycles per byte). The Z80 is halted during the transfer, and an LDIR copy would be about 48k cycles. Splitting it into 9 transfers of 256 bytes cost about 28.5k cycles, because each C descriptor setup is about 1.9k cycles, so use few descriptors or build them once. The 60 fps loop kept its timing (167.7k cycles per frame).
- Keyboard: ZGDK's notes say DMA chunks of 64 bytes or more lost key releases in the emulator. A single 2304-byte transfer lost none in a short press/release test, but it is worth retesting on real hardware.
- Hardware cannot rotate, so spins and tumbles use pre-rotated frames in the table. Flip flags mirror each 16 px tile separately, so a mirrored skater also needs its column order reversed.
- Budget: 15 pages (105 frames, 235 KB) fit, so about 100 frames.

### Frame file pipeline
- The 48x48 frames are PNGs with a transparent background in `assets/skater/`, sorted by name (`pump_000.png` and so on). `tools/assets2zeal.py` converts them at build time into `bin/skater.zfr` (frame table, 8-byte header `ZFR1`, count, columns, rows, then frames in the column-by-column tile layout). It also accepts a GIF or a strip image.
- At startup the program opens each file in the current directory, then in `h:/bin/`, and `argv[1]` (scene.zsc) and `argv[2]` (skater.zfr) override both. Both files are streamed through the bounce buffer by DMA, the scene's tiles straight into video memory and the skater's frames into `palloc` pages. A missing or invalid file prints an error and exits.
- Art: the skater is generated with PixelLab, character "Skater Large 3" (id `825ffed6-7db4-42ba-8a20-afa142d108cc`): 64x64 canvas, side view, 2 directions, at most 24 colors, made from text alone with no style image. The left-facing skater is the east art flipped by the hardware.
- Why 64x64 and a shrink: PixelLab draws the figure at a scale set by the canvas, not by the figure size. A 48x48 canvas always gave a figure about 30 px tall (three tries), and a style image locks that scale even on a larger canvas. A 64x64 canvas without a style image draws a 61 px figure in a bolder, more detailed style. The animations come back on an 88x88 canvas.
- `tools/fit_frames.py` shrinks the generated frames to fit: `python tools/fit_frames.py --src assets/skater_src --out assets/skater`. The pump animation sets one scale (0.72, so the standing figure is 44 px tall) and one anchor, saved in `assets/skater_src/fit.json`, and every animation uses them, so the skater keeps its size between animations and nothing jitters. It uses nearest-neighbor sampling to keep the pixel outline hard and warns about any frame the 48x48 frame clips. The board's bottom is at row 46 (`SKATER_FEET_Y`) and the pump's figure is centred on column 24. `assets/skater_src/` holds the generated originals (named `<animation>_NNN.png`) and `assets/skater/` the fitted frames the build uses.
- Keep new animations on this character, and generate them one direction (east) at a time to save credits. Do not put objects such as "a ramp" in a prompt, because the model draws them into the frames (the first air pose got a red ramp and had to be redone).
- `tools/make_test_gif.py` generates a 105-frame numbered test animation, to exercise the full 15-page table. Point `--skater` of `tools/assets2zeal.py` at its GIF to use it (it cannot produce the animation header, so it is only for the loader).

### Skater animations

60 frames in 9 RAM pages (of 105 and 15 allowed), and 75 palette colors for the skater. The build writes `build/generated/skater_frames.h` with `SKATER_ANIM_<NAME>_FIRST` and `_COUNT` for each animation, which the code uses instead of frame numbers. Frames are numbered alphabetically by animation name.

| Animation | Frames | What it shows |
| --- | --- | --- |
| `pump` | 8 | Crouch held for about three frames, then a rise. Frame 7 is the standing pose. In the game. |
| `air` | 4 | Neutral pose in the air: knees bent, board under the feet, arms out. |
| `indy` | 8 | Indy grab: crouched, hand down on the board between the feet. |
| `melon` | 8 | Melon grab: the board turns up beside the body and the front hand takes it. |
| `method` | 8 | Method air: stretched out and tilted back, board behind. It is the most dramatic and the widest. |
| `spin180` | 8 | Half turn: from facing right, through the back, to facing left. |
| `spin360` | 8 | Full turn: through the back and front, back to the side. |
| `bail` | 8 | Falls off and tumbles backwards, with the board flipping away. |

All of these come back unclipped in the 48x48 frame. The grabs and the method air are readable but rough, since a text-driven animation does not follow the grab description exactly, and they should be judged in motion in the game. Regenerating any one costs 1 generation.

**Hand cleanup.** `assets/skater/` is the source of truth for the build: the CMake step globs its PNGs, so edited frames go into the game on the next build with no other step. `fit_frames.py` never overwrites a fitted frame that already exists (only `--force` does), so edits survive refits of new animations. To start a frame over, delete it from `assets/skater/` and rerun `fit_frames.py`. Rules for edited frames: 48x48 RGBA, alpha either 0 or 255 (the converter treats alpha below 128 as transparent), do not paint with the backdrop color (it is palette index 0, which is transparent on sprites), keep the board's bottom on row 46 and the figure centred on column 24, and keep the total palette under 255 colors (the build prints the count). `assets/preview/*.gif` are derived previews and are regenerated by hand (see the Python snippet in the chat history, or just rebuild them with the same frames).

**Previewing animations.** The game has a preview mode (`src/preview.c`) for checking animations without riding: on the title screen or the pause screen, press B (Z) to enter it and the skater stands on the floor looping one animation. R (W) and L (Q) step through the animations in the order of the table above (pump first), Left and Right turn the skater around, Up and Down change the speed (6 game frames per animation frame by default), and B (Z) pauses on the current frame. Start returns to the screen you came from. `assets/preview/<name>.gif` has each animation as a 4x looping GIF for viewing on the desktop.

## Background and half-pipe

The scene is two full-screen layers, converted to tiles by `tools/assets2zeal.py` into `bin/scene.zsc`:
- **Layer 1, the pipe** (`assets/pipe.png`, transparent where the skater rides): drawn by code in `tools/make_scene.py`, so its curve matches the physics exactly. The pipe is 288 px wide inside two 16 px decks. Its geometry is written to `assets/pipe_profile.h` (lip at y=96, a vertical wall down to y=128, quarter-circle transitions of radius 80 px, flat floor at y=208, centres at x=96 and x=224). The surface is a light coat over layered plywood, with a metal coping tube at each lip.
- **Layer 0, the background** (`assets/background.png`): a 320x96 sky at the top from PixelLab, over a plywood back wall of 48x48 px sheets, which repeats every 3 tiles. The sky options are in `assets/sky/` (`sunset.png`, `day.png`, `dusk.png`, each 320x96). Switch with `python tools/make_scene.py --sky assets/sky/<name>.png`, which rewrites `background.png`, `pipe.png` and `pipe_profile.h`.
- **One shared palette** for the skater, pipe, background and font (142 of 256 colors now: skater 75, pipe 10, background 54, font 2). Index 0 is transparent on layer 1 and on sprites, so no opaque pixel uses it. The tool stops with an error if more than 255 colors are used.
- **Tile budget** (256 tiles): tile 0 is blank, the scene takes 177 (sky 120, the pipe about 45, the wall 9), the font 41, and tiles 238 to 255 are the skater's two 9-tile buffers: 218 of 238 used, about 20 free. If the sky grows too costly, switch to a simpler sky or merge near-identical tiles.
- The scene file is loaded by reading the tile set through one temporary RAM page and DMAing each 63-tile chunk to tile VRAM, then loading the palette and the 20x15 tile maps.
- Verified in the emulator: every pixel of the screen matches the source art, apart from the skater.

## HUD and text

Text on layer 1 over the scene, in the same shared palette.

- **Font.** 41 glyph tiles at 16x16: space, `!`, `-`, `.`, `0`-`9`, `:`, `A`-`Z`. A 5x7 bitmap font drawn at 2x (10x14 px) with a 1 px dark shadow. `tools/make_font.py` writes the glyph strip `assets/font.png` from its built-in table (run it by hand, like `make_scene.py`); `tools/assets2zeal.py --font` appends the 41 tiles to the tile set as one contiguous block (tile 177 now, never merged with scene tiles) and writes `HUD_FONT_FIRST_TILE` to `build/generated/hud_font.h`.
- **Printing.** ZGDK's `ascii_map()` maps the four contiguous ascii ranges onto the font tiles once at startup, and `hud_tilemap_put_s_layer()` prints into the layer 1 tile map. `src/hud.c` wraps this: `hud_text`, `hud_text_centered`, `hud_u16` (zero padded), `hud_clear_row`, `hud_clear`.
- **Undoing text.** Layer 1 holds the pipe art, so clearing must restore it, not write blanks: `scene.c` keeps the loaded layer 1 tile map and `scene_restore_layer1()` / `scene_restore_row()` re-upload it (300 bytes, 15 `gfx_tilemap_load` calls). Only rows 0-2 (sky, transparent on layer 1) hold the HUD during play; screen text on other rows simply gets restored when the screen changes. The one exception is the high score table, where ZGDK's own `hiscore_show()` blanks layer 1 while it is up.
- Budget: 218 of 238 scene tiles (scene 177 + font 41), 142 of 256 palette colors (+2 font colors), about 20 free tiles left.

## Half-pipe physics

`src/rider.c` moves the skater, once per 60 Hz frame, in fixed point (1/64 pixel, 1/64 pixel per frame) with no floating point.
- **Surface table:** `tools/make_scene.py` also writes `assets/pipe_profile.c`, one entry per pixel of arc length from the left lip down the left wall, across the floor and up the right wall: the board's screen position and the unit tangent scaled by 64. Only the left half is stored and the right half is mirrored (see Program memory below). The physics and the drawn pipe share the same numbers.
- **Riding:** the skater has a distance `s` along the table and a speed `v`. Gravity accelerates it along the slope (`5/64` px per frame squared times the tangent's y), so it rolls back and forth, and rolling resistance takes 0.2% of its speed per frame. The speed is capped at 5 px per frame. Starting from the lip at rest, it reaches about 4 px per frame on the floor, and a swing from lip to lip takes about 2.5 seconds.
- **Pumping:** press B (Z on the keyboard). The pump animation plays (24 frames, 3 per animation frame), and at frame 16, when the legs extend, the skater gains 0.5 px per frame in its direction of travel, but only on a transition (not on the flat). One pump per press, and no new one until it finishes. Pumping does not work in the air.
- **Pushing:** on the flat, left and right on the d-pad push up to 2 px per frame, which is how to get going from a stop.
- **Leaving a lip:** at either end of the table the skater leaves along the tangent, straight up the wall, with the exit speed capped at 3.1 px per frame and a 0.5 px per frame sideways drift inward, so it comes down on the transition and not on the wall. The cap makes the highest air 62 px above the lip, which is the most that fits on screen (the sprite is held at the top edge beyond that).
- **Flying:** ordinary gravity, plus left and right on the d-pad leaning up to 1 px per frame sideways. The air is limited to between the walls.
- **Landing:** when the skater is falling and the board reaches the surface at its column, it lands there. Its velocity is projected onto the slope, and the part into the slope is lost.
- **Drawing:** the board is drawn at the surface point, moved inward by up to 10 px on steep parts so the skater clears the wall. It faces the direction of travel.
- **Measured in the emulator,** pumping at best every 24 frames: the first air comes after about 2 seconds, with heights from a small hop to 60 px above the lip depending on pump timing, and landing 40 to 70 px in from the wall. Not pumping, the skater keeps swinging for a long time. The feel is untested with a real controller, so `GRAVITY`, `PUMP_BOOST`, `LAUNCH_MAX` and the resistance in `src/rider.c` are first guesses.
- **Program memory:** the pipe surface is stored as its left half only (223 entries of 1-byte x, y, tx, ty, about 0.9 KB), and `pipe_x()`, `pipe_y()`, `pipe_tx()`, `pipe_ty()` mirror it for the right half (x becomes 320 - x, ty changes sign). The middle entry is the centre of the floor, so the full table has 445 entries. `printf` was dropped too (2.6 KB for two error messages); errors are written with `write()`. The program's code and data end at `s__HEAP` = 0xB018 (about 28.0 KB with the HUD, scoring, screens, the music tracker, its pattern pool, the 3 KB song store and the sfx module) and may still grow to the bounce buffer at 0xE000, about 12 KB more.

## Tricks and bails

In `src/rider.c`, once the skater is in the air:
- **Starting a trick:** pressing A starts a grab and pressing Y a spin, chosen by the d-pad direction held at that moment (see Controls). Only one trick runs at a time; the next can start as soon as the previous one finishes, so a long air can hold several.
- **Playing:** a trick's animation runs at 3 game frames per animation frame, so an 8-frame trick takes 24 game frames (0.4 s). The direction held during a trick still leans the skater.
- **Grabs hold:** after a grab has played through, the skater keeps the grab pose for as long as A is held, then returns to the neutral air pose when A is released. The grab counts from the moment it has played through, whether A is still held at landing or not.
- **Spins turn:** a 180 leaves the skater facing the other way; a 360 does not. In the air the skater faces into the pipe from the launch, and only spins change that; on landing the direction of travel takes over again.
- **Landing:** a trick that has finished (or a grab that is held past its animation) is credited on landing: `rider.combo` holds the finished tricks of the air (up to 4) and `rider.landed_n` plus `rider.landed_height` report the combo and the air's height above the lip for one frame. Three landings are a **bail** instead: while a trick is still playing; on the near-vertical **wall**, where the surface tangent x is under `LAND_TX_MIN` (16 of 64, the steep part above the transition where the board would smack the deck); or **fakie**, facing the other way than the direction of travel, which is what an odd number of 180s leaves behind. `rider.bail_reason` records which check failed and the HUD popup names it (`FAKIE!`, `SLAM!`, `BAIL`) so the player learns the rules. A bail plays the animation (8 frames at 4 game frames each, then 30 frames on the ground), halves the speed, ignores the controls, and loses the tricks of that air (`rider.bailed` for one frame, `rider.bail_count`).
- **Neutral air pose:** when no trick is playing, the 4-frame air animation loops at 6 game frames per frame.
- **Tested in the emulator** with scripted key taps: indys credited on landing (2 airs, 2 tricks), 180s flipping the facing twice in one air, a late 180 turning into a bail with the right animation and timing, and method, melon and 360 selected by their direction modifiers. The landing angle rules too: a 180 landed on the way down bails fakie for 0 points, a right-leaning air that lands high on the wall (tangent x 6 of 64) bails, and both after a clean INDY that still lands and scores.

## Scoring and run structure

`src/score.c` and `src/game.c`, all fixed point, 16 bit saturating (the high score table is 16 bit).

- **Per-air combos.** `rider.c` now collects every completed trick of an air in `rider.combo[0..combo_n)` (up to 4) instead of a single pending trick. A clean landing reports the whole list for one frame (`rider.landed_n`, `rider.landed_height`); a bail wipes the air's list.
- **Score of an air:** each trick scores `base × height factor × repeat penalty`, and the air's sum is multiplied by the number of tricks in it (up to 4). Base values (first guesses): indy 100, melon 150, method 200, 180 250, 360 400. The height factor is `1 + height/32` (up to just under 3x at 62 px). Each repeat of the same trick within one attempt scores half of the previous, down to an eighth. A bail scores nothing and loses the air's list (the combo is per air, so it needs no separate reset).
- **Run structure** (`src/game.c`): title → 3 attempts of 60 seconds (`ATTEMPT_FRAMES`, `ATTEMPTS`) → judges' screen after each attempt (score, tricks landed, bails, best trick) → final score → high score table → title. An attempt only ends when the clock hits 0 and the skater is back on the board and not bailing, so a big air at the whistle is not cut short.
- **Screens**, all layer 1 text: title ("SKATEBOARD SUMMER", PRESS START, preview and quit hints), pause (START during play; START resumes, B enters the preview, Select abandons to the title), judges, final score, high score. The HUD: row 0 `SCORE 00000  TIME 60`, row 1 `TRY 1/3`, and a trick popup centered on row 2 for 90 frames (`METHOD 612`, `BAIL`). Only changed values are redrawn.
- **High scores** use ZGDK's `hiscore` module: 10 entries with 3-letter initials, ranked table drawn on layer 1, initials entry with the d-pad and B to confirm, and `hiscore_save` to `h:/skate.hsc` (verified in the emulator: a 151 point INDY inserted at rank 6 and reloaded format ZHS v1). If the score misses the table the game shows it and waits for Start. Defaults seed the table down from AAA 1500.
- **Verified in the emulator** (scripted taps): title → play → pause → preview → play, judges after each of three attempts, the table, and the save file. A scripted INDY scores exactly 153 (100 × 1.53 height, peaking 17 px above the lip) run to run, so the physics and scoring are deterministic. `dbg_state` and `dbg_time_left` globals let the console watch the flow. (The exact score depends on which game frame the scripted presses land on: the same script scored 134 once the boot load shifted the phase; what stays fixed is "one INDY, one air, no bails".)

## Music

`src/music.c` plays **ZMT tracker modules** through ZGDK's tracker (`zgdk/sound/tracker.h`): one step every `tempo/4` game frames, four hardware voices (square, triangle, saw, noise), volume per voice.

- **A song is one small file.** `tools/make_music.py` writes it from note grids (`"E5 F5 G#5 E5 ..."`, drums `k s h`) into `assets/<name>.zmt` and the build copies it next to the binary in `bin/` (the game opens `h:/bin/<name>.zmt`). A pattern is 32 sixteenth steps; tempo is frames per quarter note. A song is read whole through the scratch page at 0xE000 and copied into a `song_store` buffer (`BGM_SONG_MAX`, 3 KB): the parsed song keeps byte pointers into its source, and the scratch page is reused by every later asset load, so the source must be ordinary program RAM. All five songs are under 1 KB.
- **A pool decodes patterns on demand.** A decoded pattern costs 772 bytes of RAM, so the module keeps only `BGM_POOL_SLOTS` (4) pattern structs and points `track.patterns[]` at them. After every `zmt_tick` it decodes the pattern the arrangement moves to next from the song bytes into the slot whose pattern just stopped playing; with a 2-bar section that is seconds of margin. The ZMT file's sparse step bitmaps are the compression: a 32-step pattern is ~160 bytes on disk.
- **Five songs, one per screen.** A 2-bar pattern runs 3.7 s at tempo 28 and 4.3 s at 32, so a ~60 s loop is 16 or 14 arrangement cells; the pool keeps the RAM cost independent of the song length. The songs reuse their 2-bar patterns through the arrangement, which keeps the files small: 478-814 bytes each, all far under the 3 KB `song_store` cap.
- **Title song "HANG TEN"** (tempo 32, 112.5 bpm, ~47 s loop): long saw notes (octave 4) over a walking triangle bass (octaves 1-2) and a soft kit — transposed an octave down from the first draft, which sat too bright. **Run song "PIPE DREAM"** (tempo 28, ~129 bpm — the step clock only allows 112.5 / 128.6 / 150, and 128.6 is nearest the 120 wanted): E Phrygian dominant (the Misirlou scale), tremolo sixteenth lead (square), octave-jumping eighth bass (triangle), kick-snare-hat backbeat; five 2-bar patterns (A, A′, B, a quarter-note chorus, an offbeat-chop bridge) play as A A′ B chorus A bridge, 22 s. The tracker wraps to the first arrangement cell, so songs loop forever.
- **Judges song "GREEN ROOM"** (tempo 28, 16 cells, 59.7 s): sunny G major, square quarters over an easy backbeat, with an E minor shade and an A minor turn.
- **High-score song "TALLY HALL"** (tempo 32, 14 cells, 59.7 s): sparse tense E minor vamp, saw lead, a high wail pattern and a stinger that restarts the vamp.
- **Preview song "EMPTY POOL"** (tempo 32, 14 cells, 59.7 s): a dubby near-empty sway in C for the animation viewer.
- **Every screen has its song** (`dbg_song_err` records the last load): `show_title` loads HANG TEN (every way back to the title brings it back), START from the title loads PIPE DREAM, the end of an attempt loads GREEN ROOM, START from the judges loads PIPE DREAM again for the next attempt, the high-score table loads TALLY HALL, and entering the preview loads EMPTY POOL (leaving it back to the pause reloads PIPE DREAM so the resume has its song).
- **The table screen is the game's own.** `hiscore_add` blocks inside its own vblank loop for the initials entry (3 s hold, then hide and save), and no `bgm_tick` can run in there, so that stretch is silent no matter what. Both results — made the table and missed it — therefore land on the game's `ST_TABLE` screen after `hiscore_add` returns: `hiscore_show` again, TALLY HALL loaded, START back to the title. An earlier version only showed the musical table when the score missed the top ten, so making the table looked like a silent screen.
- **The skater stands clear of the table.** Table cells cover columns 5..14 (x 80..240), so on the table screens the skater is parked standing in the left margin (`SKATER_PARK_X`, cluster at x 8..72): `skater_park()` presents it there once before `hiscore_add` blocks (the game loop can't move sprites during the initials entry), and the `ST_TABLE` placement branch keeps it there. Sprite video RAM is live hardware for all 128 slots, and the game only writes the skater's six: whatever the OS boot screen left in the other slots renders with the game's tiles (the ghost skater at the left edge was that), so startup blanks slots 6..127 with a zeroed `gfx_sprite` at (-16,-16).
- **Voice 4 carries the effects.** `src/sfx.c` plays one-shots through ZGDK's `sfx` module (`zgdk/sound/sfx.h`) at **VOL_100**, the level the song basses use, so effects stand out: each effect is a list of linear frequency-ramp segments on one voice (VOICES 1-3 stay with the songs, so effects never cut music — and `zmt_play_step` leaves a voice completely alone on empty steps, so the tracker never touches the effect voice mid-effect). `fx_start` chirps up a fourth when START starts a run or another attempt, `fx_air` is a sawtooth air swing 500→1800→700 Hz when `rider.launched` fires at a lip (a noise version is kept commented out: the emulator's noise model is inaccurate, real hardware may prefer it), `fx_land` a two-note square arpeggio when a combo scores, `fx_bail` a sawtooth falling 520→60 Hz on a wipeout. Order per the module: chip reset (`zmt_reset` in `bgm_init`), tracker, then `fx_init` — and `fx_tick`/`fx_restore` ride the same loop block as `bgm_tick`, `fx_restore` un-muting the effect voice after the pause's `zmt_sound_off`.
- **Frozen screens mute.** Only the pause is silent: it calls `zmt_sound_off()` and stops ticking the sequencer, because a held note would otherwise ring on; the blocking high-score entry is muted the same way before `hiscore_add`. The preview is no longer silent — it plays its own song.
- **Cost**: the ZGDK tracker and sfx code plus their globals, four 772-byte pool slots and the 3 KB `song_store`: code and data now end at `s__HEAP` = 0xB018 (~28.0 KB total), leaving ~12 KB below the scratch page. Songs cost nothing in the program and 478-814 bytes each on the card.
- **Headless checks**: sound registers are write-only, so the console can't read the music; what it can prove is that the game survives 50 s of the title song (which keeps decoding patterns for other songs' worth of pool churn), that START switches to the run song (`dbg_song_err` = 0 after both loads, frame heartbeat still climbing), and that the scripted INDY and fakie runs still score (`tricks=1 bails=0 score=140` / `tricks=0 bails=1`) with `zmt_tick` every frame. Scripts wait 8M t-states before the first press: boot now reads the title song too and takes 6-7M, and an ENTER that lands mid-load is dropped. Probe globals must be defined in exactly one translation unit: sdcc resolves an undefined global to address 0 with only an `ASlink-Warning-Undefined Global`, and a write to page-0 addresses overwrites the Z80 reset/interrupt vectors and kills the machine at the next syscall — treat that warning as an error. Two scripts run the whole three-attempt game (~1.9G t-states; a 60 s attempt is ~613M at the measured ~170k t-states per frame) and read `dbg_state` at the judges and at the table (`state=5`, `song_err=0` after the final START, with and without the initials entry — the default table is active when no `skate.hsc` is on the card; note headless `-H .` writes `h:/skate.hsc` straight into the repo, so keep a copy of a real one out of the way when running those scripts).

### Risks to prototype first
- Done: 105 frames read from a real file into 15 OS-allocated pages, streamed by DMA into double-buffered tiles and swapped at vblank, including a mirrored (left-facing) skater and transparent sprite corners. Screenshots from 14 points through the cycle, including the last pages, decoded to the right frame. Quitting frees the pages: the OS relaunch allocated all 105 frames again.
- Measured: the 242 KB load took about 100k cycles through the emulator's host filesystem. That says nothing about a TF card or ROM disk, so the load time is still open for real storage.
- Still open: confirm on real hardware that VRAM writes during the active display do not disturb the picture. The emulator showed no tearing or corruption.

## Build and test

CMake with the Zeal Dev Environment (ZDE), which builds in a container with SDCC 4.4.0 using ZDE's own copies of Zeal-8-bit-OS, Zeal-VideoBoard-SDK and zeal-game-dev-kit. `gif2zeal` and `tiled2zeal` come from `Zeal-VideoBoard-SDK/tools` through the `gif2zeal()` and `tiled2zeal()` CMake helpers. Run these from WSL in this folder:

```sh
export ZDE_USE=podman ZDE_PATH=$HOME/zeal-dev-environment
$ZDE_PATH/zde cmake                    # configure on the first run, then build; outputs bin/sksum.bin
zeal-native -r ~/.zeal8bit/roms/default.img -u bin/sksum.bin -m bin/sksum.map -H .
```

Use `default.img` as the ROM: it mounts the host folder as drive `h:`. `os_with_romdisk.img` does not (its OS is built without `CONFIG_ENABLE_EMULATION_HOSTFS`), so opening `h:/...` fails there with error 6. With `-H .` the frame file is found at `h:/bin/skater.zfr`.

`zeal-headless --console` takes the same arguments and scripts the test with `press`, `run`, `rb` and `screenshot`. A game frame is about 167.7k tstates (1 second = 10M), and booting plus loading the sprite pages and title song from hostfs takes 6-7M tstates, so scripted sessions press nothing before 8M; budget in game seconds, not command counts. Use `press`/`release` pairs, not `tap`: a tap can fall entirely between two `input_read()` polls, and two taps back to back can lose one edge. PPM screenshots come out with 565 colors bit-replicated, so compare against e.g. (255,251,239), not (248,248,232), for the HUD ink.

WSL's own SDCC is 4.5.0, which differs from the other environments, so build through `zde cmake` rather than the host `cmake`.

## Checklist

### Engine
- [x] CMake project building in ZDE, with the asset pipeline as build steps
- [x] 48x48 skater streamed from a RAM frame table by DMA, double buffered, swapped at vblank
- [x] Frame table loaded from a file into OS-allocated pages (up to 105 frames)
- [x] Scene (palette, two tile layers, tile set) loaded from a file
- [x] SNES controller and keyboard input through ZGDK
- [x] Halve the pipe surface tables (mirror the two sides) to free program memory, and drop printf
- [x] Load through a bounce buffer and DMA so no page is ever remapped: the program may grow to about 40 KB
- [x] Clean exit that restores the text console from every screen
- [x] Sound: `zvb_sound` initialised, a note sequencer for music (ZGDK tracker), five original surf-rock songs from tools/make_music.py loaded from `h:/bin/*.zmt` with a RAM pattern pool
- [x] Five songs of about 60 s loops, one per screen: title, run, judges, high-score table and animation preview (see the Music section)
- [x] One-shot effects on the fourth voice that ZGDK's sfx module keeps free (`src/sfx.c`: start chirp, air whoosh, landing arpeggio, bail fall)

### Half-pipe play
- [x] Riding physics along the surface table: gravity, resistance, pushing on the flat
- [x] Pumping on the transitions
- [x] Launching off the lip, flight, leaning, landing
- [x] Five tricks: indy, melon, method, 180, 360
- [x] Bail when landing mid-trick
- [x] Per-air trick combos in the rider (up to 4 tricks in one air)
- [ ] Tune the feel with a real controller: gravity, pump boost, launch cap, trick durations
- [x] Bail on a bad landing angle (landing on the vertical wall, or coming down fakie after an odd spin)
- [ ] Lip tricks (stall, rock to fakie) if there is room

### Scoring and run structure
- [x] Trick values, height bonus, combo multiplier for distinct tricks in one air
- [x] Repeated tricks score less; a bail resets the combo
- [x] 60-second attempt timer, 3 attempts
- [x] Judges' scores after each attempt
- [x] High score table, saved to disk (h:/skate.hsc, ZGDK hiscore format ZHS)
- [x] Game-over and restart flow

### Screens and HUD
- [x] Font tiles and a text routine on layer 1 (41 tiles at 177, ZGDK ascii_map + hud.c)
- [x] HUD during play: time, score, attempt number, last trick name and value
- [x] Title screen with Start to play
- [x] Attempt-over and judges screen
- [x] High score entry and table
- [x] Pause (Start); the animation preview moved to B on the title and pause screens

### Art and animation
- [x] Skater character and 8 animations from PixelLab, fitted to 48x48
- [x] Sunset sky, plywood back wall, code-drawn pipe with coping
- [x] Animation preview mode and desktop GIFs
- [ ] Hand cleanup of the fitted frames (indy, melon and method especially)
- [ ] Crowd or judges in the background
- [ ] Bail variants, or a getting-up animation
- [ ] Title screen art and a logo
- [ ] HUD font in the game's style

### Hardware and release
- [ ] Run on a real Zeal 8-bit with the Video Board: DMA during the active display, keyboard with large DMA transfers, controller timing
- [ ] Measure the frame-table load time from a TF card
- [ ] TF card layout and a `zeal.toml` or launcher entry
- [ ] Tag a first release with the binary and asset files

### Later milestone
- [ ] Drainage pipe mode: downhill wall riding in a storm drain, reusing the skater and physics
