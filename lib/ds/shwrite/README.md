# lib/ds/shwrite

Turns `write`, `replace`, `patch`, `tee`, `rm`, `mv`, `cp`, `mkdir`, `touch`, and `chmod` into one list of changes for
the caller to store. Any refused item refuses the whole call, with a message that says what to change.

| Answer | Meaning |
|---|---|
| `SHWRITE_DONE` | `list` holds all changes (maybe none); exit code 0; `said.text` goes to output |
| `SHWRITE_REFUSED` | `list.count` is 0; exit code 1; `said.text` goes to errors |
| `SHWRITE_NOT_OURS` | `list.count` is 0, no text; the caller runs the real program (never returned for `write`, `replace`, `patch`) |

`SHWRITE_FILE` carries mode and content; `SHWRITE_GONE` marks deletion; `SHWRITE_FOLDER` records an empty directory from
`mkdir`. `passes_on` is true for `tee`. `shwrite_store` handles `>` and `>>`. A path may begin with the `place` of the
call or with `./`; both are taken off.

## Commands

- **`write [--mark SIGN]`**: reads files separated by `SIGN PATH` (default `===`). Example: `=== a.txt\nhi\n`.
  Refused: empty input, missing header, operands, duplicate paths, folders, parent files, bad paths, a header path with a
  blank or a tab or with `/` at its end. An existing file keeps its mode; a new file is `TREEROWS_PLAIN`.
- **`replace [--all] [--mark SIGN] PATH [OLD NEW]`**: replaces `OLD` with `NEW` (or input form with `=== OLD` and
  `=== NEW`). Example: `replace lib/one.c "int one;" "int two;"`. Refused: empty or >64 KiB `OLD`, `OLD == NEW`,
  missing file, an `OLD` that begins with `-` without `--` in front of it, 0 matches (shows nearest match), or 2+
  matches without `--all` (shows count and first two lines).
- **`patch [-p0|-p1]`**: applies a unified diff over one or more files. Example: `--- a/x\n+++ b/x\n@@ -1 +1 @@\n-a\n+b\n`.
  Hunks are read by line counts and may move by up to 200 lines when one place fits. `new file mode 100755` and
  `new mode N` set the mode in every section kind, including `rename` and `copy`; without `new mode`, a rename or copy
  keeps the source mode. A line of a patch that belongs to no hunk refuses the patch, so do names in quotes; `git log -p`
  has such lines. An old line with `\ No newline at end of file` fits only at the very end of the file, and it cannot be
  empty. Refused too, with the number of the line: a hunk head without numbers, unsupported modes, binary patches.
  Refused as well, in front of a section, between two and behind the last one: the lines `Binary files X and Y differ`
  and `Only in X: NAME` that `diff -r` writes, because the patch does not hold that change. A sentence of a mail in
  exactly this form is refused too; other text is skipped in front of the first section and behind a signature `-- `,
  but not a line that begins with `@@ -`. Between the last line of a hunk and the next section a line that begins with
  `+`, `-`, a blank, `\` or `Binary files ` is refused too, unless it is the signature. Not noticed are other lines of
  `diff`, such as `File X is a directory while file Y is a regular file`, and its lines in other languages.
  Refused as well: one of the two lines of a rename or copy alone, two kinds of change in one section, bad counts,
  a section that names no file, duplicate files, targets that already exist,
  non-empty deleted files, missing `\n` in the middle, two names without rename/copy, `-p2`, operands, or >1 MiB input.

| Word | Rule |
|---|---|
| `tee [-a] PATH...` | writes input (or appends with `-a`) and sets `passes_on` |
| `rm [-r\|-R] [-f] PATH...` | removes files, links, or folders with `-r`; `-f` ignores missing paths |
| `mv [-f] FROM... TO` | moves files, links, or folders; always carries the source mode |
| `cp [-r\|-R] [-f] FROM... TO` | copies files or folders (`-r`); existing targets keep their own mode; named links are `NOT_OURS` |
| `mkdir -p PATH...` | emits `SHWRITE_FOLDER` when missing; ignores existing folders; refuses files |
| `touch PATH...` | creates empty plain file when missing; ignores existing files or folders |
| `chmod +x PATH...` | sets `TREEROWS_EXECUTABLE` on plain files; skips folders and executables; refuses missing |

## Decided by us

- A line inside a file that begins with the mark sign and a space needs `--mark`.
- `replace` takes texts as two words or behind `=== OLD` and `=== NEW`; overlapping places count for uniqueness.
- A hunk may move by up to 200 lines when exactly one place fits; `patch` is always ours.
- The same path twice is refused, including a patch series that touches a file twice.
- Links are never written through; empty folders (`SHWRITE_FOLDER`) live only until the end of the line.
- It does not ask who may write where, and stores nothing.

## Limits

512 changes, 4,096 words, 16 MiB input and output buffer, 1 MiB patch, 64 KiB old text in `replace`, `shwrite_list` of
about 17.2 MB (keep `static`).

## Tests

| File | Covers |
|---|---|
| `tests/shwrite_write_test.c` | multi-file `write`, all-or-nothing refusal, byte fidelity, `--mark`, full paths, modes, `shwrite_store`, limits |
| `tests/shwrite_replace_test.c` | duplicate matches, `--all`, overlaps, nearest-line hints, multiline, texts with `-`, UTF-8 clipping, refusals |
| `tests/shwrite_patch_test.c` | 28 git 2.53 patches (including `renamed_and_made_a_program`), shifts, lost lines, counts, half renames, bare last lines, differences outside of a hunk, mail, `-p0`/`-p1` |
| `tests/shwrite_files_test.c` | `mv`, `cp`, `rm`, `mkdir`, `touch`, `chmod`, `tee`, mode rules, self-moves, `NOT_OURS` |
| `tests/shwrite_form_fuzz.c` | fuzzes `write` round-trip and `replace` against linear `memcmp` model |
| `tests/shwrite_patch_fuzz.c` | fuzzes arbitrary patches and `textdiff` round-trips plus refusal with `Only in a: x` in front or `+x` behind |
