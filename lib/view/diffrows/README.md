# lib/view/diffrows

A change of code, as `git diff` prints it, as rows with line numbers, in windows for the `DiffView` of JUI. Pure: no
files, no clock, memory of the caller. **The patch must stay where it is as long as the rows are used**: `diffrows`
(446 KB) holds places in it and no text.

| Function | Content |
|---|---|
| `diffrows_index` | reads the patch once; `row_count` rows follow |
| `diffrows_window` | writes up to `count` rows from row `first` on and says how many |
| `diffrows_unfold` | opens the folded part at this row; false for any other row. The rows behind it get new numbers |
| `diffrows_place`, `diffrows_row` | from a row to file, side and line, and back. A line inside a folded part leads to the row of that part |
| `diffrows_path` | the whole name of the file on this side |

| Kind of row | Numbers | Text |
|---|---|---|
| `DIFFROWS_SAME`, `DIFFROWS_ADDED`, `DIFFROWS_REMOVED` | old and new, 0 on the side where the line is not | the line |
| `DIFFROWS_HEADING` | none | one for each file: `lib/one.c`, `renamed: two.c, from one.c`, `mode 100644 to 100755: run.sh`, `new, binary: one.png`, `deleted: one.c` |
| `DIFFROWS_FOLDED` | of its first line | `12 unchanged lines` |

- **Folds.** An unchanged part of more than 8 lines is folded, but for the 3 lines beside a change. The first 4,096 such
  parts are folded, further ones stay open.
- **Text.** At most 240 bytes. A longer line is cut at the border of a character, gets `…` behind that and has `cut` set. Bad UTF-8
  (each byte), control characters except the tab, and characters that show as nothing or turn the reading direction become
  `U+FFFD`. So a line that ends in CR LF ends in this sign.
- **No newline at the end of the file** is the mark `without_newline` of the last line and no row.
- **Between two hunks** stands no row: the numbers jump.

## What is refused

A refused patch leaves no rows. The answer comes with a number.

| Answer | Number |
|---|---|
| `DIFFROWS_TOO_LONG` | its bytes; 8 MiB is the most |
| `DIFFROWS_TOO_MANY_FILES`, `DIFFROWS_TOO_MANY_HUNKS` | how many there are; 512 and 4,096 are the most |
| `DIFFROWS_NOT_UNDERSTOOD` | the first line that is no part of a patch, so that nothing is left out in silence |

Not understood are a text before the first file (`git show`), a merge with several parents, and numbers of hunks that do
not follow one another. A name is only taken when it is sure: the old one begins with `a/` and the new one with `b/`, and
`---` and `+++` agree with the lines before them. So patches with `diff.mnemonicPrefix`, `diff.noprefix` or `-R` are refused,
but for renames and copies without changed lines: there git writes the bare names.

A window reads its hunk from the start. In one hunk of 20,000 lines that is a quarter of a millisecond.

## Tests

`diffrows_lines_test` makes 200 changes of a file, writes each as a patch and walks both files again beside the rows.
`diffrows_heading_test`, `diffrows_fold_test`, `diffrows_text_test` and `diffrows_limit_test` cover each rule at its edge.
`diffrows_fuzz` takes any bytes, patches with one wrong byte, and good patches with the walk over both files.
