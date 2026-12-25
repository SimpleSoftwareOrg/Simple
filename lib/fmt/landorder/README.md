# lib/fmt/landorder

The orders of the landing programs and what they answer. The one who writes an order and the one who reads it use the same tables, so they cannot
misunderstand each other. Pure: no I/O, no allocation, no writable static data. The texts of a record that was read point into the text it was
read from.

The first line is `landorder FORM 1`, the last one `end`; each line ends with a line feed. A line is a mark, one space and the value. Every line
of a form is always there, in this order; what does not apply is `0`, forty zeros or an empty text. So each record has one text, of at most
262,144 bytes. `landorder_write` appends it, and leaves the buffer at its old length when it refuses.

| Form | Lines, then the rows: as many as the line with their count says |
|---|---|
| `fit` | repository N1024, latest H40, make W, landing D, time L, question H64, undoes D, changes C16; for each change: change P, commit H40, author T255, message B65536 |
| `move` | repository N1024, moves W, old H40, new H40, writer L, question B1024, order B262144, answer B262144, reds C16, agreements C64; for each red: red N512, because W, proof D; for each agreement: the lines of `agreement`, its folders directly behind it |
| `agreement` | agreement P, commit H40, who D, kind W, class W, settled L, cluster D, epoch D, run L, run-cluster D, run-epoch D, undoes D, folders C32; for each folder: folder N255 |
| `copy` | repository N1024, place N1024, name N255, old H40, new H40, key T1024 |
| `fitted` | order H64, result W, with P, why T400, steps C16, found D, paths C512, targets C256; for each step: tree H40, made H40, built-on W, built-on-landing D, layout W, protected W, folders C32, its folders directly behind it, each folder N255; for each path: path N4096; for each target: target N255 |
| `moved` | order H64, result W, commit H40, landing D, why T400 |
| `copied` | order H64, result W, commit H40, why T400 |
| `not-agreed` | change P, commit H40, who D, why W, settled L, cluster D, epoch D, run L, run-cluster D, run-epoch D |

| Kind | Value |
|---|---|
| N, T | up to so many bytes, none below 0x20 and none 0x7F; N is never empty |
| H | exactly so many small hex digits |
| W | one word of its list in `src/landorder_forms.c`; in the record its place in that list, from 1, so 0 is "not set" and is refused when writing |
| D, L, C | a number without sign or zero in front: up to 4294967295; up to 18446744073709551615; a count up to its limit |
| P | change and version: `57.2`, each a D |
| B | the number of bytes, a line feed, exactly so many bytes of any kind, a line feed that is not counted |

| Fault | When, with the number of the line that was being read |
|---|---|
| `unknown form` | the first line is not that of the form that was asked for |
| `cut off` | the text ends before the line feed of a line, inside a block, or without `end`; each shorter piece of a good text, the empty one too |
| `line unknown`, `line twice`, `line missing` | another mark than the one that must stand here: no mark of this form; one that belongs before this place; one that belongs behind it |
| `bad value` | the value is none of its kind, a line has no space, `end` has something behind it, or no line feed follows a block |
| `too long`, `too many` | a text or block above its limit, or the whole text (then line 0); a count above its limit |
| `text after end` | anything behind the line `end` |

Lines are counted from 1, those inside blocks too, so an editor shows the same number. After a refusal the record is all zeros.

- **Never half a result:** a program that is stopped leaves a text without `end`, and that is `cut off`. An exit code alone proves nothing; who
  starts the program reads the text.
- **A block says how long it is**, so a message may hold any line, also `end` or a whole order of ours.
- `order` in a result is the sha256 of the bytes of the order. The one who gave the order compares it; this module only looks at its form.
- **It reads forms, it judges nothing:** that `fits` has a tree for each step, or that `undoes` belongs to `taking-back`, is asked by those who
  use it. `found` is the number of all paths in conflict, `paths` how many are named. When the names are so long that writing says `too long`,
  the program names fewer of them; `found` stays.
- **A `no` is a form of its own,** never a kind of `agreement`. Who reads agreements and does not know this form refuses the text: it never takes
  a no for a yes. `why`: a reader, an owner, or the piece of work was stopped.
- `settled`, `cluster` and `epoch` are the key of the settled question that proves the yes or no of an owner; all three 0: no question was asked.
  `run`, `run-cluster` and `run-epoch` are the run of the agent that read; all three 0: a person did. This module does not ask whether one is
  missing. `class` is believed only over the account of the link. `who` is there to be read and proves nothing.
- `read-after` is a reading after the landing. `not-here` means: this copy of the repository lacks a commit that the order names; it is no fault of
  the change. `landing` in `moved` is the newest number in the lines `Landing:` of the branch, 0 when there is none.
- A **step** of `fitted` stands for each change up to and with the first that does not fit; that one has forty zeros as `tree` and `made`. With
  `refused` and `not-here` there is none. `built-on-landing` is the newest landing built on it, 0 without one. `folders` is what the step changes,
  or for a taking back what that landing changed.
- **What the program does not know is `not-known`,** and whoever reads it takes that for the strictest. The names of the folders may say too much
  and never too little: neighbours are joined to the folder above them until at most 32 are left. The root folder is `.`.
- `key` is the path of a file, never what is in it. A refusal is a fault and a line; it repeats no value.

A `landorder` has about 62 KB: keep it static. A buffer of `LANDORDER_STORE_BYTES` takes the longest text and its closing zero.

- `tests/landorder_form_test.c`: the fixed text of each form, the smallest and the largest, every length of a cut text, refusals when writing.
- `tests/landorder_refuse_test.c`: each named refusal when reading, with its line.
- `tests/landorder_fuzz.c`: all eight forms; what is accepted is written back byte for byte and is `cut off` without its last bytes.
