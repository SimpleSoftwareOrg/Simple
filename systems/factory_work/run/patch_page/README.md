# patch_page

Turns a part of a checked patch into rows a person or an agent can read before it is published. It is pure: no I/O, no events, no
allocation. `run.screen` and `run.tools` show the same rows, in different sizes.

`patch_page_write(into, patch, ask)` writes part `ask->part`, counted from 0, and returns how many parts there are, how many rows this one
has, and which lines of the whole patch look like a key or a path of this machine. A part has at most `ask->rows` rows and `ask->bytes` bytes, a row at most
`ask->width` bytes and a line break. `into` needs room for `ask->bytes` and an end. A width under 24 has no parts. A part past the last is empty.

## The first column says what a row is, the second is its line

After the first column stands the number of the line in the patch, right-aligned and as wide as the last one, and a space:

```
#  5 @@ -1,3 +1,5 @@
   6 six
-  7 seven
+  8 7
```

A row of the page's own and a row that goes on have blanks there. The number comes after the sign, so the first byte of a row still says what it is.

| First column | The row is |
|---|---|
| `#` and a space | a line of the patch itself: `diff`, `index`, `---`, `+++`, `@@`, `\ No newline` |
| `#`, blanks, `^ line 12 looks like a key or a path of this machine` | the page's own: it points at the row above, line 12 of the patch |
| `#`, blanks, `Lines to look at: 12 in part 1, 453 in part 3` | the page's own, first in every part: where to find the first six such lines |
| `+`, `-`, space | a line of a file: added, removed, unchanged |
| one of these, blanks and `…` | the row above goes on |

Which one a line is follows from the line counts of the hunk it is in, as `git apply` reads it, not from how the line looks. So a file
with a line `++ b/other.md` or `@@ -1 +1 @@` shows `+ 8 ++ b/other.md` and `+ 9 @@ -1 +1 @@`, never a row with `#`. A file's line that starts
with `…` shows `<U+2026>` there.

## Nothing is hidden

What is published becomes public, so the reader must see all of it, above all a key or a path of this machine: no text is replaced by stars,
as `../viewlog` does in a log. (A patch with the model key itself never gets here: the scan refuses it.) `../hide` only points: a line in
which it finds something gets the row above, is counted in `marked`, and the first six line numbers are in `lines`. The count is of the
whole patch, so the first part already tells of a place in the last one. If there is more than one part, every part begins with the row
"Lines to look at". Its room (7 rows of at most 72 bytes) is set aside in every part, so where a part ends does not depend on it. A page under 52 bytes wide or
under 14 rows high has no such row. A lone word after a slash (`/rows`, `/^#/`) is not pointed at.

## Nothing is unseen

| Input | Shown |
|---|---|
| tab | `<tab>` |
| the text `<tab>`, `<U+...` or `<0x...` in a file | `<U+003C>tab>` and so on: a mark of the page and the same text in a file differ |
| a space at the end of a line | `<U+0020>` |
| control characters, direction marks, zero-width and other blank or private characters, spaces that are not U+0020 | `<U+202E>` and so on |
| a byte that is not UTF-8 | `<0xFF>` |

Letters that look alike (Latin and Cyrillic "a") are not marked.
