# patch: check whether an untrusted agent's patch may be applied

`patch` reads the text of `git diff --cached --no-ext-diff --no-textconv --binary --no-renames --no-color
--full-index BASE` and says whether the patch may be applied and what it changes. It is pure: no allocation,
no I/O, no events, no recursion and no writable static data. The caller passes the bytes and a `patch_sum`
and owns both.

## Interface

`patch.h` declares:

| Declaration | Meaning |
|---|---|
| `PATCH_FILES_MAX` 64, `PATCH_BYTES_MAX` 262144, `PATCH_PATH_MAX` 240, `PATCH_ROWS_BYTES` 8192, `PATCH_NO_FILE` 65535 | Caps and the no-bad-file marker |
| `patch_verdict` | `PATCH_GOOD` 0, `PATCH_EMPTY` 1, `PATCH_MALFORMED` 2, `PATCH_MANY_FILES` 3, `PATCH_DENIED` 4, `PATCH_LINK` 5, `PATCH_SUBMODULE` 6, `PATCH_BINARY` 7, `PATCH_ODD_PATH` 8, `PATCH_TOO_LARGE` 9, `PATCH_BAD_MODE` 10 |
| `patch_sum` | `added`, `removed`, `rows_bytes`, `files`, `bad_file` and the row buffer `rows[PATCH_ROWS_BYTES]` |
| `patch_check(bytes, len, sum)` | Clears `sum`, checks the patch and returns its verdict |
| `patch_path_ok(path, len)` | Whether a path has an allowed length, alphabet and segments |
| `patch_path_denied(path, len)` | Whether a path is denied |
| `patch_hunk(line, len, old_lines, new_lines)` | Whether a line is a hunk header, and how many old and new lines its body has; for a reader that shows a patch |

`patch_check` clears all of `sum` first and sets `bad_file` to `PATCH_NO_FILE`. A NULL `sum`, or NULL
`bytes` with `len > 0`, is `PATCH_MALFORMED`. `len == 0` is `PATCH_EMPTY`. `len > PATCH_BYTES_MAX` is
`PATCH_TOO_LARGE` before any parsing. `bad_file` is the zero-based file number of the first file that caused
a per-file verdict; it stays `PATCH_NO_FILE` for `PATCH_GOOD`, `PATCH_EMPTY` and `PATCH_TOO_LARGE`.

## Verdicts in order

For one file the first verdict that applies wins: `PATCH_MANY_FILES` when it would be file 65; `PATCH_ODD_PATH`
when its path fails `patch_path_ok` (which includes a quoted `diff --git` path); `PATCH_DENIED` when
`patch_path_denied` holds; `PATCH_LINK`, `PATCH_SUBMODULE` or `PATCH_BAD_MODE` for a mode line or the mode of
an index line whose mode is `120000`, `160000`, or anything other than `100644` and `100755`; `PATCH_BINARY`
for a header line `GIT binary patch` or starting `Binary files `, and for an added line with bytes that are no text (no valid
UTF-8; a control character other than tab, also U+0080 to U+009F; a carriage return anywhere but at the end of the line, because it
hides text on a terminal; U+202A to U+202E and U+2066 to U+2069, which make a line read differently from what it does). Git calls a file
binary only when it sees a NUL near its start. Removed and unchanged lines may hold such bytes, they are public already.
A file that needs them, for example a fuzz seed with control bytes, goes in by hand. The patch is checked
as a whole, never in pieces, so no letter is cut; `PATCH_MALFORMED` for anything else that
does not fit the grammar, a NUL in a body line, or a body that ends early. Parsing stops at the first verdict;
counts and rows already recorded stay in `sum`.

## Input grammar

Each file starts with `diff --git a/P b/P`, whose two halves are equal (the remainder after `diff --git ` is
`a/P b/P` with length `2n + 5`). Optional header lines are `new file mode MODE`, `deleted file mode MODE`,
`old mode MODE` followed by `new mode MODE`, and `index HEX..HEX [MODE]`. Every header line ends in `\n`
and each HEX has at most 40 digits. Every file states a mode in at least one of these lines, else it is
`PATCH_BAD_MODE`. A non-empty file has `---` and
`+++` lines naming its path or `/dev/null`: `--- /dev/null` only for a new file, `+++ /dev/null` only for a
deleted file, and otherwise the names must match the path. It then has one or more hunks
`@@ -START[,COUNT] +START[,COUNT] @@ anything` (a missing COUNT is 1). An empty new or deleted file and a
pure mode change have no `---`/`+++` and no hunks. Only the last hunk body line may omit its `\n`.

A hunk body has exactly `old_count` old lines and `new_count` new lines: a ` ` line counts on both sides,
`-` counts old, `+` counts new. A `\` line counts for nothing. It must be exactly `\ No newline at end of file` and stand
right behind the last line of its side: after a `-` line the old count is used up, after a `+` line the new count, after a
` ` line both. Anywhere else it is `PATCH_MALFORMED`: `git apply` joins the lines around it, which a reader of the patch
does not see. A body line is never read as a header, whatever its text. `added` and `removed`
count `+` and `-` body lines.

## Paths

`patch_path_ok` accepts 1 to 240 bytes over `A-Z`, `a-z`, `0-9`, `.`, `_`, `/`, `+`, `@`, `-`, with no
leading `/` and no empty, `.` or `..` segment. `patch_path_denied` compares without regard to ASCII case:
any segment `.git`, `.buckconfig.d` or one of `patch_agent_names`; a first segment `.github` or `gate`; the whole path
`.gitmodules`; or a last segment `.gitattributes`, `.lfsconfig`, `.buckconfig` or `.buckconfig.local`.

`patch_agent_names` are the files and folders from which coding programs take instructions by themselves: `AGENTS.md`,
`AGENTS.override.md`, `CLAUDE.md`, `CLAUDE.local.md`, `GEMINI.md`, `.cursorrules`, `.mcp.json`, `opencode.json`,
`opencode.jsonc`, `.claude`, `.agent`, `.agents`, `.opencode`, `.gemini`, `.cursor` and `.codex`. The sparse checkout
of a clone hides the same names (`apps/factory/clone_rows`); a test there goes red when a name is added to only one of
the two lists. The clone hides a name as it is spelled here, the patch check refuses every spelling.

## Protected files

A repository can name the files that judge its changes in `tools/guard/files.tsv`: path, tab, how to compare. `patch_guard(ask, sum)` takes
the rows of a checked patch and the bytes of that list and gives one row `<who> <path>\n` for each changed file that a line covers,
those of the owner first. A line covers its path and all that lies below it, with or without a slash at its end. `readers`: two readers must agree, and the owner when the change makes the file looser
(`lines_open`, `lines_shut`, `numbers_max`, `numbers_min`, `toml_lists`). `owner`: the owner must agree (`sealed`, `judge` and every way this code does not know). When several
lines cover a file, the worst counts. A line without a tab cannot be read, so every file asks the owner. The list itself always asks two readers. This only marks: `tools/guard` compares the content and
decides. A row that does not fit in `PATCH_GUARD_ROWS_BYTES` is left out, `files` and `owner_files` count
it. `unread_files` is `file_count` of the question less the rows it got.

## Rows

For each accepted file, in patch order, one row `<S> <added> <removed> <path>\n` is placed in `sum.rows`,
where `S` is `A` for a new file, `D` for a deleted file and `M` otherwise. `+x` follows the letter when the patch
makes the file executable (a new file or a `new mode` of `100755`), `-x` when its `new mode` is `100644`:
`A+x 12 0 tools/run.sh`. No blank stands between them, so a row always has four fields. A row that does not fit in the
remaining `PATCH_ROWS_BYTES` is left out whole and all later rows are omitted. `rows` is not NUL-terminated;
`rows_bytes` is its length.

## Files

- `patch.h`: the public contract.
- `src/patch_path.c`: `patch_path_ok` and `patch_path_denied`.
- `src/patch_parse.c`: line reading, diff headers, metadata, hunks and bodies.
- `src/patch_rows.c`: verdict shape checks, row formatting and the row buffer.
- `src/patch_guard.c`: `patch_guard`.
- `src/patch_check.c`: the top-level verdict order, limits and `patch_check`.
- `tests/patch_check_test.c`, `tests/patch_path_test.c`: the numbered tests of the design.
- `tests/patch_shape_test.c`: shapes that `git diff` never prints, each with its verdict, and good shapes with their
  rows, `+x` and `-x` included.
- `tests/patch_fuzz.c` (`c_fuzz`): the input as it is, and as a choice of patch lines, keeps the verdict range, the
  row and file caps, gives the same `sum` twice, and every row of a good patch has a known letter and mark and an
  allowed, non-denied path.
