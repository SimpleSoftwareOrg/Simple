# patch_page

Turns a part of a checked patch into rows a person or an agent can read before it is published. It is pure: no I/O, no events, no
allocation. `run.screen` and `run.tools` show the same rows, in different sizes.

`patch_page_write(into, patch, ask)` writes part `ask->part`, counted from 0, and returns how many parts there are, how many rows this one
has and in how many places of it something is hidden. A part has at most `ask->rows` rows and less than `ask->bytes` bytes, a row at most
`ask->width` bytes and a line break. `into` needs room for `ask->bytes` and an end. A width under 24 has no parts. A part past the last is empty.

## The first column says what a row is

| First column | The row is |
|---|---|
| `#` and a space | a line of the patch itself: `diff`, `index`, `---`, `+++`, `@@`, `\ No newline` |
| `+`, `-`, space | a line of a file: added, removed, unchanged |
| one of these and `…` | the row above goes on |

Which one a line is follows from the line counts of the hunk it is in, as `git apply` reads it, not from how the line looks. So a file
with a line `++ b/other.md` or `@@ -1 +1 @@` shows `+++ b/other.md` and `+@@ -1 +1 @@`, never a row with `#`. A file's line that starts
with `…` shows `<U+2026>` there.

## Nothing is unseen

| Input | Shown |
|---|---|
| tab | `<tab>` |
| control characters, direction marks, zero-width and other blank or private characters, spaces that are not U+0020 | `<U+202E>` and so on |
| a byte that is not UTF-8 | `<0xFF>` |
| a word that `hide_step` hides: a key's form, the value after `TOKEN=`, a path of the machine | stars, as many as its bytes, and counted in `hidden` |

A hidden word that goes over two parts counts in both. Letters that look alike (Latin and Cyrillic "a") are not marked.
