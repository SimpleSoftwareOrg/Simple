# lib/fmt/textdiff

The difference of two texts as `git diff` writes it, line by line, in pieces. Pure: no I/O, no allocation, no writable static data.
A `textdiff` has 4,856,168 bytes and belongs to the caller: keep it static, never on the stack.

| Function | Does |
|---|---|
| `textdiff_begin` | compares the two texts and says one of the answers below |
| `textdiff_next` | gives the next piece of the output; false when all were given |
| `textdiff_stat` | the added and removed lines, before, between and after the pieces |

| Answer | Pieces |
|---|---|
| `TEXTDIFF_CHANGED` | `---` and `+++` with the two names, then the hunks |
| `TEXTDIFF_SAME` | none |
| `TEXTDIFF_BINARY`: a zero byte in one of the texts | `binary, N bytes to M bytes`, and the counts are 0 |
| `TEXTDIFF_BAD_NAME`: a name is empty or holds a newline or a zero byte | none |
| `TEXTDIFF_TOO_LONG`: more than 16 MiB on one side | none |
| `TEXTDIFF_TOO_MANY_LINES`: more than 65,536 lines on one side | none |

- **A piece holds until the next call.** Names and texts must stay where they are until the last piece was taken.
- **Lines around a change:** `around`, normally `TEXTDIFF_AROUND` (3). Any number is good.
- **What is not written:** the lines `diff --git`, `index` and modes. Names are printed as given: `a/`, `b/`, `/dev/null`, quotes, and the
  tab that git puts behind a name with a blank are the caller's work. `lib/view/diffrows` needs the `diff --git` line.
- **Like git, not always the same.** Of 1,000 changes of this repository 974 came out byte for byte as git 2.53 writes them. Most others
  differ in the place of a block among equal lines: there git also looks at the indent (`diff.indentHeuristic`), this module does not.
  In 2 git wrote one or two lines more on each side than needed; with `--minimal` it had our numbers. `patch` applied all 1,000.
- **Zero bytes.** One anywhere means binary; git looks at the first 8,000 bytes only.
- **The limit of work.** The difference is the smallest one up to 1,024 removed and added lines among those that stand on both sides.
  Behind that the rest is shown as removed and added: right, but longer than needed. Lines that stand on one side only cost no search.
- **Time**, one run on a workstation: 0.04 ms for 500 lines with 20 changed, 16 ms for 65,536 lines in another order, 76 ms for 16 MiB on
  each side whose lines begin with the same 245 bytes.
- **Not here:** merging, differences of words, colours, moved blocks.

## Tests

- `textdiff_test`: missing last newline, lines around, places of groups, headings, answers and counts.
- `textdiff_git_test`: twenty pairs with the output of `git diff --no-index`; git's own patches prove the reader of the tests.
- `textdiff_random_test`: 5,000 random pairs; the patch gives the new text, and the number of lines is the smallest.
- `textdiff_limit_test`: 65,536 lines, 16 MiB, 1,024 edits.
- `textdiff_fuzz`: any bytes and texts that look like patches, with the checks of the random test, in both directions.
