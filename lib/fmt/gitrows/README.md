# lib/fmt/gitrows

Reads what git writes for one commit: the list of files, and their contents one after the other, in pieces of any
length. Pure: it starts no program and opens no file. A reader is memory of the caller; all zero is the beginning.

| Function | Reads |
|---|---|
| `gitrows_listing_next` | the output of `git ls-tree -r -z -l COMMIT`; both `-z` and `-l` are needed |
| `gitrows_contents_next` | the output of `git cat-file --batch`, which gets the ids on its input |
| `gitrows_listing_over`, `gitrows_contents_over` | true when nothing was refused and the input ended behind a whole row or object |

`rest` is the unread part of the caller's piece. Each call takes something off its front and gives one answer. Call until
`GITROWS_MORE`, then bring the next piece; at the end of the input ask `over`:

```c
while (gitrows_listing_next(&listing, &rest, &row) == GITROWS_ROW) keep(&row);
```

| Answer | Meaning, and what is filled besides `number` |
|---|---|
| `GITROWS_MORE` | the piece is used up |
| `GITROWS_ROW` | one file: `object`, `path`, `size`, `mode`. A repository inside has the size 0 and no content |
| `GITROWS_OBJECT` | an object begins: `object`, `type`, `size` |
| `GITROWS_BYTES` | the next part of its content: the same and `bytes` |
| `GITROWS_WHOLE` | all of it came, only now it may be stored: `object`, `type`, `size` |
| `GITROWS_MISSING` | git does not have this `object`; the next one follows |
| `GITROWS_BAD_ROW`, `GITROWS_UNKNOWN_MODE`, `GITROWS_PATH_TOO_LONG`, `GITROWS_CONTENT_TOO_LONG` | refused, nothing else is filled |

- **Number.** Rows and objects are counted from 1. A refusal carries the number of the refused one and stays: each later
  call says the same and takes nothing.
- **Pointers.** `object` and `path` point into the reader and hold until the next call; `bytes` points into the piece.
- **Limits.** Path 255 bytes, content 16 MiB, ids of 40 or 64 small hex digits. The true size above the limit is not told.
- **Not checked:** whether a path climbs (`treerows_path_ok` in `lib/ds/treerows` does that), whether rows are sorted or
  stand twice, whether the bytes belong to the id. The size `BAD`, which git writes when an object is not there, is a bad row.
- **Not here:** starting git, writing objects, history.

| Test | Covers |
|---|---|
| `tests/gitrows_listing_test.c` | the recorded rows, limits, the field of the size, modes, ids, refusals |
| `tests/gitrows_contents_test.c` | the recorded contents, a missing object, the four types, wrong heads and ends |
| `tests/gitrows_cut_test.c` | all recordings cut at every byte and byte by byte; which beginnings are over |
| `tests/gitrows_listing_fuzz.c`, `tests/gitrows_contents_fuzz.c` | any text and any cut; what was read is printed again and equals the input |

The recordings `tests/*.bin` are git's output for two invented repositories with the same seven files, one with ids of 40
digits and one with 64. The third object that was asked for does not exist.
