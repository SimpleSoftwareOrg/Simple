# lib/fmt/splice

The smallest single piece that turns one content into another, and the way back. So an edit can be stored as what changed and not as the
whole file. Pure: no files, no clock, no memory of its own.

| Function | Does |
|---|---|
| `splice_of` | compares two contents and gives the place, the number of removed bytes and the new bytes |
| `splice_apply` | puts such a piece into the old content and appends the new content to `into` |

| Kind | When | `change` |
|---|---|---|
| `SPLICE_SAME` | both contents are equal, also when both are empty | all zero |
| `SPLICE_FILLED` | the old content is empty, the new one is not | all new bytes |
| `SPLICE_EMPTIED` | the new content is empty, the old one is not | all old bytes go |
| `SPLICE_CHANGED` | everything else | the piece |

| Answer | When |
|---|---|
| `SPLICE_APPLIED` | the new content stands behind what `into` held |
| `SPLICE_NO_FIT` | the place or the removed length is outside of the old content |
| `SPLICE_NO_ROOM` | `into` is too small, or had run over before |

- **One piece.** Several places changed in one file give one piece that covers all of them, with the unchanged part between them inside.
- **Characters.** When both contents are valid UTF-8 the piece begins and ends between two characters, so a person can read a log. A letter
  and an accent of its own are two characters and can be parted. Other contents are cut at any byte.
- `change.bytes` points into the new content. `into` needs one byte more than it will hold; an empty new content needs none.
- A refusal leaves the text in `into` as it was. The old content and the new bytes must not lie in the room of `into`.
- A piece fits by its numbers only. Whether it was made from this very content, the caller must know, for example by a digest.
- Not here: merging, several pieces for one file, unified diffs (`lib/fmt/textdiff`), a limit for the size.

**Time** for contents of 16 MiB on a workstation in use, one core, `-O2`: `splice_of` about 30 to 70 ms, `splice_apply` about 1 to 11 ms.

| Test | Covers |
|---|---|
| `tests/splice_test.c` | each kind, overlap of beginning and end, two places, cyrillic and longer characters, bytes that are no text |
| `tests/splice_apply_test.c` | pieces that do not fit, rooms that are too small, what stood in `into` before |
| `tests/splice_random_test.c` | 10,000 random pairs: applied they give the new content, and a slow search finds no smaller piece |
| `tests/splice_fuzz.c` | any two contents, any place and removed length, the byte behind the room |
