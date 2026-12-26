# tools/lake/usage/marks

Remembers how far each file was read, so that a later run opens only what is new. Reads and writes the text of the marks and
decides what to do with a file. It opens nothing itself: files are read through `usage_files` (`tools/lake/usage/lines`).

One line per file, in the order of the list, tabs between the columns; then one last line:

| Column | What |
|---|---|
| offset | the place behind the last whole line that was read, never more than the size |
| check | the first 8 bytes of SHA-256 over the last 256 bytes before the offset (fewer at the start of a file), as a number |
| the rest | the line of the file in the list, as it was then (`tools/lake/usage/list`): kind, account, model, inode, size, changed, path |

| Last line | What |
|---|---|
| `answers`, length | the bytes of `answers.tsv` that hold the rows of all these files |

A text without its last line, or with any wrong line, is refused as a whole. An accepted text writes back byte for byte.

## The rule

| Result | When |
|---|---|
| `USAGE_MARK_SKIP` | same kind, inode, size and change time; nothing is opened |
| `USAGE_MARK_CONTINUE` | same kind and inode, the file is larger, and the 256 bytes before the offset are the same |
| `USAGE_MARK_WHOLE` | anything else |

A file with a new change time that did not grow was written anew, so it is read whole: equal last bytes prove nothing there.
One case stays unseen: a file written anew in its old place, larger than before, with the same 256 bytes before the offset.

The caller owns `files.sources`, `files.index` and `marks` (one for each source). Paths point into the text.

## Tests

`usage_marks_test` and `usage_marks_fuzz`: raw bytes and almost right texts; what is accepted writes back byte for byte.
