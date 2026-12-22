# patch_page

Turns a part of a checked patch into rows a person or an agent can read before it is published. It is pure: no I/O, no events, no
allocation. `run.screen` and `run.tools` show the same rows, in different sizes.

`patch_page_write(into, patch, ask)` writes part `ask->part`, counted from 0, and returns how many parts there are, how many rows this one
has, and which lines of the whole patch look like a key or a path of this machine. A part has at most `ask->rows` rows and `ask->bytes` bytes, a row at most
`ask->width` bytes and a line break. `into` needs room for `ask->bytes` and an end. A width under 24 has no parts. A part past the last is empty.

## The first column says what a row is

| First column | The row is |
|---|---|
| `#` and a space | a line of the patch itself: `diff`, `index`, `---`, `+++`, `@@`, `\ No newline` |
| `# ^ line 12 looks like a key or a path of this machine` | the page's own: it points at the row above, line 12 of the patch |
| `+`, `-`, space | a line of a file: added, removed, unchanged |
| one of these and `…` | the row above goes on |

Which one a line is follows from the line counts of the hunk it is in, as `git apply` reads it, not from how the line looks. So a file
with a line `++ b/other.md` or `@@ -1 +1 @@` shows `+++ b/other.md` and `+@@ -1 +1 @@`, never a row with `#`. A file's line that starts
with `…` shows `<U+2026>` there.

## Nothing is hidden

What is published becomes public, so the reader must see all of it, above all a key or a path of this machine: no text is replaced by stars,
as `../viewlog` does in a log. (A patch with the model key itself never gets here: the scan refuses it.) `../hide` only points: a line in
which it finds something gets the row above, is counted in `marked`, and the first six line numbers are in `lines`. The count is of the
whole patch, so the first part already tells of a place in the last one. A lone word after a slash (`/rows`, `/^#/`) is not pointed at.

## Nothing is unseen

| Input | Shown |
|---|---|
| tab | `<tab>` |
| the text `<tab>`, `<U+...` or `<0x...` in a file | `<U+003C>tab>` and so on: a mark of the page and the same text in a file differ |
| a space at the end of a line | `<U+0020>` |
| control characters, direction marks, zero-width and other blank or private characters, spaces that are not U+0020 | `<U+202E>` and so on |
| a byte that is not UTF-8 | `<0xFF>` |

Letters that look alike (Latin and Cyrillic "a") are not marked.
