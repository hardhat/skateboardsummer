#!/usr/bin/env python3
# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full text.

"""
make_music: write the five songs as ZMT files (title, play, judges, table,
preview) into the --out-dir folders (assets/ to keep, bin/ for the game to
load from h:/bin/).

ZMT is the tracker format src/music.c plays with ZGDK's tracker: one zmt_tick
per game frame, and one pattern decoded into RAM at a time (zmt_pattern_rom_load
when the arrangement moves on), so the songs live in files, not in the program.
A pattern is 32 sixteenth steps and the tempo is frames per quarter note, so a
step is tempo/4 frames. Songs take voices 1 to 3 (lead, bass, noise drums);
voice 4 stays free for the effects, the ZGDK sfx convention. An arrangement cell
repeats patterns, and the tracker wraps to the first one when the list runs out,
so a song loops forever. The target is a loop around 60 s.

Step tokens: '.' hold, '-' note off, notes like 'C5' or 'F#4', and drum hits
'k' kick, 's' snare, 'h' hat on the noise voice. A '.' after a drum hit stops
it, so hits ring short.
"""
import argparse
import struct
from pathlib import Path

SEMI = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
NOTE_OFF = 108  # the last of the tracker's 109 note slots
WAV = {"square": 0, "triangle": 1, "saw": 2, "noise": 3}
VOL = {0: 0xF0, 25: 0xF2, 50: 0xF4, 75: 0xF6, 100: 0xF8}  # the tracker volume cells
DRUM = {"k": 24, "s": 64, "h": 96}  # noise dividers: three colors of hiss


def note(tok):
    semi = SEMI[tok[0]] + (1 if tok[1] == "#" else -1 if tok[1] == "b" else 0)
    return int(tok[-1]) * 12 + semi


def steps(line, drums):
    toks = line.split()
    assert len(toks) == 32, f"{len(toks)} steps: {line}"
    out = []
    for i, t in enumerate(toks):
        if t == ".":
            out.append(NOTE_OFF if drums and i > 0 and toks[i - 1] in DRUM else None)
        elif t == "-":
            out.append(NOTE_OFF)
        else:
            out.append(DRUM[t] if drums else note(t))
    return out


def voice(wave, vol, line):
    return (WAV[wave], VOL[vol], steps(line, wave == "noise"))


def pattern_bytes(voices):
    """a voice bitmap, then per voice: a 32-bit step bitmap and the cells of each set step,
    cells in note, wave, fx1, fx2 bit order, as the loader reads them"""
    out = bytearray([sum(1 << i for i, v in enumerate(voices) if v)])
    for v in voices:
        if v is None:
            continue
        wave, vol, notes = v
        bits, cells = 0, []
        for i, n in enumerate(notes):
            hdr, data = 0, []
            if n is not None:
                hdr |= 1
                data.append(n)
            if i == 0:
                hdr |= 2 | 4  # every voice sets its wave and volume at step 0
                data += [wave, vol]
            if hdr:
                bits |= 1 << i
                cells.append(bytes([hdr] + data))
        out += struct.pack("<I", bits)
        out += b"".join(cells)
    return out


def zmt(title, tempo, patterns, arrangement):
    out = bytearray(b"ZMT\x00")
    out += title.encode("ascii").ljust(12)[:12]
    out.append(tempo)
    out.append(len(patterns))
    bits = (1 << len(arrangement)) - 1
    out += struct.pack("<II", bits & 0xFFFFFFFF, bits >> 32)
    for p in arrangement:
        out += bytes([p, 0xFF])  # 0xFF: no arrangement effect
    for p in patterns:
        out += pattern_bytes(p)
    return out


# "PIPE DREAM": the run song. A surf run down the pool. E Phrygian dominant
# (E F G# A B C D), the Misirlou scale, tremolo-picked sixteenths, octave-
# jumping eighths on the bass, a kick and snare backbeat.
# Tempo 28 frames a quarter note: 7 frames a sixteenth, about 129 bpm (the frame
# clock only allows 112.5, 128.6, 150 ...; 128.6 is the closest to 120).
PLAY = [
    [  # A: the main riff
        voice("square", 75,
              "E5 F5 G#5 E5 E5 F5 G#5 E5 A5 G#5 F5 E5 F5 G#5 A5 G#5 "
              "E5 F5 G#5 E5 F5 G#5 B5 A5 G#5 F5 E5 . E5 - . ."),
        voice("triangle", 100,
              "E2 . E2 . E3 . E2 . E2 . E2 . B2 . B1 . "
              "E2 . E3 . E2 . B2 . B1 . B2 . B2 . - ."),
        voice("noise", 50,
              "k . h . s . h . k . h k s . h . "
              "k . h . s . h . k . h . s . s s"),
        None,
    ],
    [  # A': the riff back, climbing to a stop
        voice("square", 75,
              "E5 F5 G#5 E5 E5 F5 G#5 E5 A5 B5 C6 B5 A5 G#5 F5 E5 "
              "F5 G#5 A5 B5 C6 B5 A5 G#5 A5 G#5 F5 E5 F5 . - ."),
        voice("triangle", 100,
              "E2 . E2 . E3 . E2 . E2 . E2 . B2 . B1 . "
              "E2 . E2 . B2 . B1 . E2 . E2 . B2 . - ."),
        voice("noise", 50,
              "k . h . s . h . k . h k s . h . "
              "k . h . s . h . k . h . s s s s"),
        None,
    ],
    [  # B: the answer, over A then B
        voice("square", 75,
              "A5 B5 C6 A5 A5 B5 C6 A5 D6 C6 B5 A5 B5 C6 D6 C6 "
              "B5 C6 D6 B5 C6 D6 E6 D6 C6 B5 A5 . A5 - . ."),
        voice("triangle", 100,
              "A1 . A1 . A2 . A1 . A1 . A1 . E2 . E2 . "
              "B1 . B1 . B2 . B1 . B1 . B1 . F2 . F2 ."),
        voice("noise", 50,
              "k . h . s . h . k . h k s . h . "
              "k . h . s . h . k . h . s . s s"),
        None,
    ],
    [  # C: the chorus, quarters over B with a tritone turn, then the riff dust
        voice("square", 75,
              "B5 . B5 . C6 . D6 . B5 . . . G#5 . A5 . "
              "B5 . A5 . G#5 . A5 . E5 F5 G#5 E5 . - . ."),
        voice("triangle", 100,
              "B1 . B1 . B2 . B1 . B1 . B1 . F2 . F2 . "
              "E2 . E2 . E3 . E2 . E2 . E2 . B2 . B1 ."),
        voice("noise", 50,
              "k . . . s . . . k . . . s . . . "
              "k . . . s . . . k . s . s s s ."),
        None,
    ],
    [  # D: the bridge, offbeat chops over a B pedal, hats closing in
        voice("square", 50,
              ". . A5 . . . B5 . . . A5 . . . B5 . "
              ". . G#5 . . . A5 . . . G#5 . . . A5 ."),
        voice("triangle", 100,
              "B1 . B1 . B1 . B1 . B1 . B1 . B1 . B1 . "
              "B1 . B1 . B1 . B1 . B2 . B2 . E2 . E2 ."),
        voice("noise", 50,
              "h . h . h . h . h . h . h . h . "
              "h . h . h . h . h h h h s s s ."),
        None,
    ],
]

PLAY_ARRANGEMENT = [0, 1, 2, 3, 0, 4]  # A A' B C A D, 22.4 s before the loop

# "HANG TEN": the title song, laid back to set the scene. Long saw notes over a
# walking triangle bass and a soft kit, C major with a D minor turn.
# Played an octave down: saw lead around octave 4, bass walking octave 1 and 2.
# Tempo 32: 8 frames a sixteenth, 112.5 bpm, and each 2-bar pattern 4.3 s.
# Six patterns over eleven cells is about 47 s, and with the four-slot pattern
# pool of src/music.c it keeps decoding sections as the song goes around.
TITLE = [
    [  # A: over C, easy quarters
        voice("saw", 50,
              "E4 . . . G4 . . . E4 . . . D4 . . . "
              "C4 . . . . . . . D4 . E4 . - . . ."),
        voice("triangle", 75,
              "C2 . . . G1 . . . C2 . . . G1 . . . "
              "C2 . . . E2 . . . G1 . . . A1 . . ."),
        voice("noise", 25,
              "k . . . h . . . s . . . h . . . "
              "k . . . h . k . s . . . h . . ."),
        None,
    ],
    [  # A': the turn back down
        voice("saw", 50,
              "E4 . . . G4 . . . A4 . . . G4 . . . "
              "E4 . . . . . . . D4 . C4 . - . . ."),
        voice("triangle", 75,
              "C2 . . . G1 . . . C2 . . . G1 . . . "
              "A1 . . . F1 . . . G1 . . . C2 . . ."),
        voice("noise", 25,
              "k . . . h . . . s . . . h . . . "
              "k . . . h . k . s . s . s . h ."),
        None,
    ],
    [  # B: lifting over F
        voice("saw", 50,
              "A4 . . . G4 . . . E4 . . . G4 . . . "
              "A4 . . . . . . . B4 . A4 . G4 . . ."),
        voice("triangle", 75,
              "F1 . . . C2 . . . F1 . . . C2 . . . "
              "A1 . . . E2 . . . G1 . . . G1 . . ."),
        voice("noise", 25,
              "k . . . h . . . s . . . h . . . "
              "k . . . h . k . s . . . h . . ."),
        None,
    ],
    [  # B': the peak, over D minor then G
        voice("saw", 50,
              "B4 . . . A4 . . . G4 . . . E4 . . . "
              "D4 . . . E4 . . . G4 . . . A4 . . ."),
        voice("triangle", 75,
              "D2 . . . A1 . . . E2 . . . B1 . . . "
              "C2 . . . G1 . . . G1 . . . G1 . . ."),
        voice("noise", 25,
              "k . . . h . . . s . . . h . . . "
              "k . . . k . h . s . . . s . h ."),
        None,
    ],
    [  # C: the high countermelody in eighths
        voice("saw", 50,
              "G4 . A4 . B4 . C5 . B4 . A4 . G4 . E4 . "
              "G4 . A4 . G4 . E4 . D4 . C4 . - . . ."),
        voice("triangle", 75,
              "C2 . . . C2 . . . G1 . . . G1 . . . "
              "A1 . . . A1 . . . G1 . . . G1 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h . s . h . "
              "k . h . k . h . s . s . s . h ."),
        None,
    ],
    [  # tag: settling back to C, leaving room before the loop wraps
        voice("saw", 50,
              "C4 . . . . . . . D4 . . . E4 . . . "
              "G4 . . . . . . . E4 . . . C4 . - ."),
        voice("triangle", 75,
              "F1 . . . . . . . A1 . . . E2 . . . "
              "C2 . . . . . . . G1 . . . C2 . . ."),
        voice("noise", 25,
              "k . . . . . . . s . . . . . . . "
              "k . . . . . . . s . s . h . . ."),
        None,
    ],
]

TITLE_ARRANGEMENT = [0, 1, 2, 3, 4, 5, 2, 3, 0, 1, 5]  # ~47 s, 6 patterns > the pool of 4

# "GREEN ROOM": the judges screen. Sunny G major, quarters over an easy backbeat,
# an easy wind-down after the run. Tempo 28: 16 arrangement cells make 59.7 s,
# and the 6 patterns cycle through the pool of 4 with a whole section of margin.
JUDGES = [
    [  # A: G
        voice("square", 75,
              "G4 . . . B4 . . . D5 . . . B4 . . . "
              "G4 . . . A4 . . . B4 . C5 . B4 . . ."),
        voice("triangle", 100,
              "G2 . . . G2 . . . D2 . . . D2 . . . "
              "G2 . . . G2 . . . B1 . . . D2 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h . s . h . "
              "k . h . s . h . k . h . s s s ."),
        None,
    ],
    [  # B: C
        voice("square", 75,
              "C5 . . . B4 . . . A4 . . . G4 . . . "
              "A4 . . . . . . . B4 . C5 . D5 . . ."),
        voice("triangle", 100,
              "C2 . . . C2 . . . G2 . . . G2 . . . "
              "C2 . . . A1 . . . G2 . . . G2 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h k s . h . "
              "k . h . s . h . k . h . s . s s"),
        None,
    ],
    [  # C: the E minor shade
        voice("square", 75,
              "E4 . . . G4 . . . B4 . . . A4 . . . "
              "G4 . . . . . . . A4 . B4 . G4 . . ."),
        voice("triangle", 100,
              "E2 . . . E2 . . . B1 . . . B1 . . . "
              "E2 . . . E2 . . . A1 . . . B1 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h . s . h . "
              "k . . . h . k . s . h . s s h ."),
        None,
    ],
    [  # D: D
        voice("square", 75,
              "D5 . . . D5 . . . C5 . . . B4 . . . "
              "D5 . . . B4 . C5 . D5 . . . . . . ."),
        voice("triangle", 100,
              "D2 . . . D2 . . . A1 . . . A1 . . . "
              "D2 . . . D2 . . . A1 . . . C2 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h . s . h . "
              "k . h . s . h . s . s . h h h ."),
        None,
    ],
    [  # E: the A minor turn
        voice("square", 75,
              "A4 . B4 . C5 . B4 . A4 . . . G4 . . . "
              "E5 . . . D5 . . . C5 . B4 . A4 . . ."),
        voice("triangle", 100,
              "A1 . . . A1 . . . E2 . . . E2 . . . "
              "A1 . . . A1 . . . B1 . . . F2 . . ."),
        voice("noise", 25,
              "k . h . s . h . k . h k s . h . "
              "k . h . s . h . k . h . s s s ."),
        None,
    ],
    [  # F: the turnaround home
        voice("square", 75,
              "G4 . . . . . . . A4 . . . B4 . . . "
              "D5 . . . . . . . B4 . . . G4 . - ."),
        voice("triangle", 100,
              "G2 . . . . . . . D2 . . . G2 . . . "
              "C2 . . . . . . . G2 . . . D2 . . ."),
        voice("noise", 25,
              "k . . . s . . . k . h . s . h . "
              "k . . . s . h . s . s . h . . ."),
        None,
    ],
]

JUDGES_ARRANGEMENT = [0, 1, 2, 3, 0, 4, 1, 5, 2, 3, 4, 0, 1, 5, 2, 0]  # 16 cells, 59.7 s

# "TALLY HALL": the high-score table. E minor, sparse and tense like a
# rehearsal-studio vamp, with a high wail over the top while the initials
# get punched in. Tempo 32: 14 cells make 59.7 s.
TABLE = [
    [  # A: the vamp, E minor
        voice("saw", 75,
              "E5 . G5 . A5 . G5 . E5 . . . . . . . "
              ". . B4 . C5 . B4 . A4 . . . G4 . - ."),
        voice("triangle", 100,
              "E2 . . . B1 . . . E2 . . . B1 . . . "
              "E2 . . . B1 . . . E2 . . . B2 . . ."),
        voice("noise", 50,
              "k . . . s . . . k . . . s . . . "
              "k . . . s . . . k . s . s s s ."),
        None,
    ],
    [  # B: the answer, up a fourth
        voice("saw", 75,
              "B5 . B5 . C6 . B5 . A5 . G5 . A5 . B5 . "
              "G5 . G5 . A5 . G5 . F5 . E5 . F5 . . ."),
        voice("triangle", 100,
              "B1 . B1 . B2 . B1 . G1 . G1 . A1 . A1 . "
              "B1 . B1 . B2 . B1 . E2 . E2 . B1 . E2 ."),
        voice("noise", 50,
              "k . h . s . h . k . h . s . h . "
              "k . h . s . h . s . s . h h h ."),
        None,
    ],
    [  # C: D dark
        voice("saw", 75,
              "D5 . . . E5 . . . G5 . . . E5 . . . "
              "D5 . . . . . . . C5 . D5 . E5 . . ."),
        voice("triangle", 100,
              "D2 . . . A1 . . . D2 . . . A1 . . . "
              "D2 . . . C2 . . . A1 . . . G1 . . ."),
        voice("noise", 50,
              "k . . . s . . . k . . . s . . . "
              "k . . . s . . . k . . . s . . ."),
        None,
    ],
    [  # D: the tight turn
        voice("saw", 75,
              "B4 . C5 . D5 . C5 . B4 . . . E5 . . . "
              "A5 . B5 . A5 . G5 . F5 . E5 . . . . ."),
        voice("triangle", 100,
              "B1 . . . G1 . . . B1 . . . F2 . . . "
              "G1 . . . G1 . . . B1 . . . E2 . . ."),
        voice("noise", 50,
              "k . . . s . . . . . h . s . h . "
              "k . . . s . . . k . s . s . s ."),
        None,
    ],
    [  # E: the high wail
        voice("saw", 75,
              "E6 . D6 . C6 . B5 . C6 . B5 . A5 . G5 . "
              "E5 . . . . . . . . . . . . . - ."),
        voice("triangle", 100,
              "E2 . E2 . E2 . E2 . B1 . B1 . E2 . E2 . "
              "E2 . E2 . E2 . E2 . B2 . B2 . E2 . E2 ."),
        voice("noise", 50,
              "h . h . h . h . h . h . h . h . "
              "h . h . h . h . s s s . k . . ."),
        None,
    ],
    [  # F: the stinger that restarts the vamp
        voice("saw", 75,
              "E5 - E5 - E5 - - . . . . . . . . . "
              "B5 - B5 - A5 - G5 - . . . . . . . ."),
        voice("triangle", 100,
              "E2 - E2 - E2 - - . . . . . . E2 . . "
              "B1 - B1 - B1 - E2 - . . . . . E2 . ."),
        voice("noise", 50,
              "k - k - s - - . . . . . . . . . "
              "s - s - s - h h k . . . . . . ."),
        None,
    ],
]

TABLE_ARRANGEMENT = [0, 1, 0, 2, 3, 1, 4, 2, 3, 4, 5, 0, 3, 2]  # 14 cells, 59.7 s

# "EMPTY POOL": the animation preview. A dubby near-empty sway in C, room to
# study the sprites in. Tempo 32: 14 cells make 59.7 s.
PREVIEW = [
    [  # A: C, almost nothing
        voice("saw", 50,
              "C5 . . . . . . . E5 . . . . . . . "
              "D5 . . . . . . . C5 . . . . . . ."),
        voice("triangle", 50,
              "C2 . . . . . . . G1 . . . . . . . "
              "C2 . . . . . . . G1 . . . . . . ."),
        voice("noise", 25,
              "h . . . . . . . k . . . . . . . "
              "h . . . . . . . s . . . . . . ."),
        None,
    ],
    [  # B: a little more
        voice("saw", 50,
              "E5 . . . G5 . . . E5 . . . . . . . "
              "A5 . . . G5 . . . E5 . . . D5 . . ."),
        voice("triangle", 50,
              "C2 . . . C2 . . . G1 . . . E2 . . . "
              "A1 . . . A1 . . . E2 . . . G1 . . ."),
        voice("noise", 25,
              "k . . . h . . . s . . . h . . . "
              "k . . . h . k . s . . . h . . ."),
        None,
    ],
    [  # C: over F
        voice("saw", 50,
              "F5 . . . E5 . . . D5 . . . . . . . "
              "C5 . . . D5 . . . E5 . . . . . . ."),
        voice("triangle", 50,
              "F1 . . . C2 . . . F1 . . . C2 . . . "
              "A1 . . . F2 . . . C2 . . . C2 . . ."),
        voice("noise", 25,
              "k . . . . . . . h . . . . . . . "
              "k . . . . . . . s . . . . . . ."),
        None,
    ],
    [  # D: the eighth-note lift
        voice("saw", 50,
              "D5 . E5 . F5 . G5 . A5 . . . G5 . . . "
              "E5 . D5 . C5 . . . D5 . . . . . . ."),
        voice("triangle", 50,
              "G1 . . . G1 . . . C2 . . . B1 . . . "
              "A1 . . . A1 . . . E2 . . . E2 . . ."),
        voice("noise", 25,
              "s . . . h . . . k . . . h . . . "
              "k . . . h . s . s . . . h . . ."),
        None,
    ],
    [  # E: back through G
        voice("saw", 50,
              "G5 . . . . . . . E5 . . . C5 . . . "
              "D5 . . . E5 . . . G5 . . . . . . ."),
        voice("triangle", 50,
              "C2 . . . G1 . . . C2 . . . E2 . . . "
              "G1 . . . C2 . . . G1 . . . B1 . . ."),
        voice("noise", 25,
              "k . . . s . . . h . . . h . . . "
              "k . . . h . s . . . h . s s . ."),
        None,
    ],
    [  # F: the long fade to C
        voice("saw", 50,
              "C5 . . . . . . . . . . . . . . . "
              "E5 . . . . . . . C5 . . . . . . ."),
        voice("triangle", 50,
              "C2 . . . . . . . . . . . . . . . "
              "G1 . . . C2 . . . C2 . . . . . . ."),
        voice("noise", 25,
              "k . . . . . . . . . . . . . . . "
              "s . s . . . h . . . . . . . . ."),
        None,
    ],
]

PREVIEW_ARRANGEMENT = [0, 1, 2, 3, 0, 4, 1, 2, 5, 3, 4, 0, 1, 2]  # 14 cells, 59.7 s

SONGS = {
    "play": zmt("PIPE DREAM", 28, PLAY, PLAY_ARRANGEMENT),
    "title": zmt("HANG TEN", 32, TITLE, TITLE_ARRANGEMENT),
    "judges": zmt("GREEN ROOM", 28, JUDGES, JUDGES_ARRANGEMENT),
    "table": zmt("TALLY HALL", 32, TABLE, TABLE_ARRANGEMENT),
    "preview": zmt("EMPTY POOL", 32, PREVIEW, PREVIEW_ARRANGEMENT),
}


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out-dir", type=Path, action="append",
                    help="folder to write each <song>.zmt into (repeatable)")
    args = ap.parse_args()

    for out_dir in args.out_dir or [root / "assets"]:
        out_dir.mkdir(parents=True, exist_ok=True)
        for name, song in SONGS.items():
            (out_dir / f"{name}.zmt").write_bytes(song)

    for name, song in SONGS.items():
        print(f"{name}.zmt: {len(song)} bytes, {song[0x11]} patterns, "
              f"tempo {song[0x10]}")


if __name__ == "__main__":
    main()
