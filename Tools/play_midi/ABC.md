# ABC notation in play_midi

`play_midi` plays tunes written in [ABC notation](https://abcnotation.com/wiki/abc:standard:v2.1),
the plain-text music format used by thousands of folk tune collections. It supports the
parts of ABC 2.1 that affect a single melody line's pitch and timing; other ABC is
skipped or reported as an error.

```abc
X:1
T:Twinkle, Twinkle, Little Star
M:4/4
L:1/4
Q:1/4=100
K:C
C C G G | A A G2 | F F E E | D D C2 |
```

Pitch numbering follows ABC: `C` is middle C, which is C4 (MIDI 60) on the Juzi
keyboard.

## Supported

| ABC                    | Meaning                                                        |
|------------------------|----------------------------------------------------------------|
| `C D E ... B`          | Octave from middle C (C4)                                      |
| `c d e ... b`          | The octave above (C5)                                          |
| `C,` `c'`              | Each `,` lowers an octave, each `'` raises one                 |
| `^C` `_B` `=F` `^^C`   | Sharp, flat, natural, double sharp; lasts until the bar line   |
| `C2` `C/2` `C/` `C3/2` | Length as a multiple of the unit note length `L:`              |
| `z` `x`                | Rest (with lengths as above); `Z` `Z4` rest whole bars         |
| `[CEG]`                | Chord; its length is the first note's, times any length after `]` |
| `C2-C2` `[CE]-[CE]`    | Tie, also across bar lines                                     |
| `A>B` `A<B` `A>>B`     | Broken rhythm (dotted, double dotted)                          |
| `(3CDE` `(p:q:r`       | Tuplets                                                        |
| `\|` `\|\|` `\|]` `[\|`   | Bar lines (reset accidentals)                                  |
| `\|: :\|` `::`           | Repeats (back to the last `\|:` or the start)                  |
| `\|1` `:\|2` `[1,2` `[3` | Numbered endings                                               |
| `!p!` `!mf!` `+ff+`    | Dynamics set the velocity: pppp 20, ppp 30, pp 45, p 60, mp 75, mf 90 (default), f 105, ff 120, fff 127 |
| `% text`               | Comment; `%%` directive lines are ignored                       |

## Header fields

Fields go on their own line (`K:G`) or inline in the music (`[K:G]`).

| Field         | Meaning                                                                 |
|---------------|-------------------------------------------------------------------------|
| `X:`          | Tune number. A file can hold several tunes; play_midi plays the first, or the one given with `--tune N`. In a file with `X:`, a blank line ends the tune. |
| `L:1/8`       | Unit note length. Default 1/8, or 1/16 when the meter is below 3/4      |
| `M:6/8`       | Meter: `4/4`, `C`, `C\|`, `2+3/8`, `none`. Used for `Z` rests, tuplets and the default `L:` |
| `Q:1/4=120`   | Tempo: beat length and beats per minute. Default 1/4=120. `Q:"Allegro" 1/4=120` and the older `Q:120` (in `L:` units) also work |
| `K:G`         | Key: `G`, `Bb`, `F#m`, `Dmix`, `E dorian`, `none`, plus explicit accidentals such as `K:D ^g`. Clef settings are ignored |
| `V:`          | A single voice is fine; a second voice is an error                      |

Other fields (`T:` title, `C:` composer, `w:` lyrics, ...) are accepted and ignored. Headers
are optional, so a fragment like `CDEF GABc` plays with the defaults (L:1/8, 120 BPM, C major).

## Skipped

Chord symbols (`"Am"`), grace notes (`{g}`), slurs, other decorations (`~`, `.`, `!trill!`),
lyrics and `%%` directives are skipped; they do not change what is played.

## Not supported

Multiple voices (a second `V:` or `&` overlays) are reported as errors. Parts (`P:`) play in
written order.
