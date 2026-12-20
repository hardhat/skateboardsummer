#!/usr/bin/env python3
# Copyright (c) 2026 Dale Wick
# SPDX-License-Identifier: BSD-3-Clause
# See LICENSE for the full text.

"""
make_music: write the background music as a ZMT file (assets/play.zmt) and embed
it in the program through the generated header build/generated/bgm_play.h.

ZMT is the tracker format src/music.c plays with ZGDK's tracker (zmt_rom_load and
one zmt_tick per game frame). A pattern is 32 sixteenth steps and the tempo is
frames per quarter note, so a step is tempo/4 frames. Songs take voices 1 to 3
(lead square, bass triangle, drums noise); voice 4 stays free for the effects,
the ZGDK sfx convention. An arrangement cell repeats patterns, and the tracker
wraps to the first one when the list runs out, so the song loops forever.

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


# "PIPE DREAM": a surf run down the pool. E Phrygian dominant (E F G# A B C D),
# the Misirlou scale, tremolo-picked sixteenths, octave-jumping eighths on the
# bass, a kick and snare backbeat. Six 2-bar sections: A A' B [chorus] A [bridge].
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

ARRANGEMENT = [0, 1, 2, 3, 0, 4]  # A A' B C A D, 22.4 s before the loop
SONG = zmt("PIPE DREAM", 28, PLAY, ARRANGEMENT)

HEADER = """// Copyright (c) 2026 Dale Wick
// SPDX-License-Identifier: BSD-3-Clause
// See LICENSE for the full license text.

/* Generated by tools/make_music.py, do not edit. */
#ifndef BGM_PLAY_H
#define BGM_PLAY_H

/* "PIPE DREAM", the title and run song: %(len)d bytes, %(patterns)d patterns */
#define BGM_PLAY_LEN %(len)d
#define BGM_PLAY_PATTERNS %(patterns)d

static const uint8_t bgm_play_zmt[] = {
%(body)s
};

#endif
"""


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--zmt-out", type=Path, default=root / "assets" / "play.zmt")
    ap.add_argument("--header-out", type=Path, required=True)
    args = ap.parse_args()

    args.zmt_out.parent.mkdir(parents=True, exist_ok=True)
    args.zmt_out.write_bytes(SONG)

    rows = "\n".join(
        "    " + ", ".join(f"0x{b:02X}" for b in SONG[i:i + 12]) + ","
        for i in range(0, len(SONG), 12)
    )
    args.header_out.parent.mkdir(parents=True, exist_ok=True)
    args.header_out.write_text(
        HEADER % {"len": len(SONG), "patterns": len(PLAY), "body": rows},
        newline="\n",
    )
    print(f"{args.zmt_out.name}: {len(SONG)} bytes, {len(PLAY)} patterns, "
          f"{len(ARRANGEMENT)} sections, tempo {SONG[0x10]}")


if __name__ == "__main__":
    main()
