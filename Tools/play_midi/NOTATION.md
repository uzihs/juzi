# Note notation

A small text language for writing note sequences for `play_midi`. It borrows from
ABC and MML: one token per note, lengths as fractions of a whole note, and
"sticky" values so you only write what changes.

```text
; Twinkle Twinkle, then an arpeggio and a chord
tempo=100 vel=90
C4/4 C G G | A A G/2 | F/4 F E E | D D C/2 |
(C4/8 E G C5)x2
[C4 E G C5]/2.@110 r/4
```

## Notes

| Write        | Means                                                    |
|--------------|----------------------------------------------------------|
| `C4`         | Middle C (MIDI 60), as on the Juzi keyboard              |
| `F#3`, `Bb2` | Sharps `#` and flats `b`; repeat for double (`C##4`)     |
| `C-1`, `G9`  | Lowest and highest MIDI notes (0 and 127)                |
| `E`          | No octave: reuse the last octave written (starts at 4)   |

The note letter is case-insensitive (`c4` = `C4`). Accidentals may cross the octave
boundary: `B#3` = `C4`, `Cb4` = `B3`.

## Lengths

A length follows the note as `/N`, meaning 1/N of a whole note. At the given tempo
a quarter note (`/4`) is one beat.

| Write      | Length                                         |
|------------|------------------------------------------------|
| `C4/1`     | Whole note                                     |
| `C4/2`     | Half note                                      |
| `C4/8`     | Eighth note                                    |
| `C4/12`    | Eighth-note triplet (any N from 1 to 256)      |
| `C4/4.`    | Dotted quarter (each dot adds half the last)   |
| `C4/2~/8`  | Tie: half + eighth                             |
| `C4`       | No length: reuse the last length (starts `/4`) |

## Rests

`r` is silence: `r/4`, `r/2.`, or just `r` for the current length. Rests also set
the sticky length, like notes do.

## Chords

Square brackets start notes together: `[C4 E G]/2`. The length goes after `]`;
each note may have its own velocity (`[C4@100 E G@60]`).

## Velocity

| Write       | Means                                         |
|-------------|-----------------------------------------------|
| `C4@80`     | This note only (1 to 127)                     |
| `[C E G]@80`| The whole chord                               |
| `vel=80`    | From here on (starts at 100)                  |

When a note has a length and a velocity, the length comes first: `C4/8@80`.

## Settings

Settings apply from where they appear until changed.

| Write        | Means                                            |
|--------------|--------------------------------------------------|
| `tempo=90`   | Beats (quarter notes) per minute, starts at 120  |
| `vel=80`     | Default velocity                                 |
| `oct=3`      | Octave for following notes written without one   |

## Repeats

`( ... )x3` plays the group three times; `( ... )` alone plays it twice. Repeats
can nest: `(C (D E)x2)x4`.

## Layout and comments

Whitespace and newlines separate tokens. `|` bar lines are ignored and are only
there to help you read. `;` starts a comment to the end of the line.

## Errors

Mistakes are reported with line and column, for example
`song.notes:3:7: velocity must be between 1 and 127`.
