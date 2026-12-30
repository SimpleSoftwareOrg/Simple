# tools/design/step

Reads the agreed design and check inputs from a folder and writes one `lib/fmt/checkreport` report to a file. It starts no
other program and uses static memory only: no allocation, no network.

This version implements only the checks `rules` and `examples`. The checks `design`, `empty`, and `drawing` are not in
this version and are refused with exit 2 (`not a check of this version`).

## Usage

```sh
designstep CHECK IN OUT
```

| Argument | Meaning |
|---|---|
| `CHECK` | `rules` or `examples` |
| `IN` | folder holding `agreed.design`, `result.design`, and (for `examples`) `examples.txt` |
| `OUT` | path of the report file to write |

Exit code `0` means a complete report was written, synced, and renamed into `OUT`, whatever the report says (`passed`,
`finds`, or `did not say`). Any other exit code (`2`) means no report was written. When given 4 arguments (`CHECK IN OUT`),
if `OUT` is a valid path (see Output writing and Limits) and its parent directory can be opened, any existing non-directory
entry at `OUT` is removed (best effort) so no old report can be mistaken for a new one. `OUT` is not removed when the
argument count is not 4, when `OUT` is rejected as an invalid path (empty, longer than 511 bytes, leaf longer than 220
bytes, ending with `/`, `/.`, or `/..`, equal to `.` or `..`, with the name of an input file in any folder:
`agreed.design`, `result.design`, `examples.txt`, or temp name too long for 255 bytes), or when the parent
directory cannot be opened.

## Input files

All input files must be regular files (no symlinks) of at most 65,536 bytes.

| File | Required for | Form |
|---|---|---|
| `agreed.design` | `rules`, `examples` | `designform` of kind `design` or `analysis` |
| `result.design` | `rules`, `examples` | `designform` of kind `result` |
| `examples.txt` | `examples` | lines `X<N> passed`, `X<N> failed`, or `X<N> not run` (LF only) |

## Input hash

The report's `input` field is the SHA-256 over the read files in a fixed order:

- `rules`: `agreed.design`, `result.design`
- `examples`: `agreed.design`, `result.design`, `examples.txt`

Each file is framed as:

```
<name>\n<decimal length>\n<raw bytes>\n
```

where `<name>` is the base file name (`agreed.design`, `result.design`, or `examples.txt`), `<decimal length>` has no
leading zeros (`0` for empty), and `<raw bytes>` are the exact file bytes.

## What each check reports

- `tool`: `designstep 1`
- `protected`: omitted (this version does not run `tools/guard`)
- `find` texts: control bytes (`0x00`..`0x1F`, `0x7F`, and UTF-8 C1 `0xC2 0x80`..`0x9F`) and invalid UTF-8 bytes become
  spaces, cut to at most 200 bytes on a UTF-8 character boundary. Because `checkreport` refuses blank `find` text, if
  the sanitized and cut text trims to empty (including 200 leading spaces before later text), it is replaced with
  `empty or control line`. Empty lines in `examples.txt` are reported as `empty line`.

### `rules`

- `expected` is the number of agreed rules plus `1` (the `1` is the design itself, so a design with 0 rules has
  `expected 1`, `covered 1` and passes if `result.design` matches).
- The `from` digest in `result.design` must equal the SHA-256 of `agreed.design`; otherwise a finding `wrong_from` is
  recorded.
- Each agreed rule with a row in `result.design` is copied into the report and adds `1` to `covered`. A rule `not checked
  REASON` counts as covered and is kept in the report. (`not checked` without a reason is refused by `designform` with
  exit 2.)
- Each agreed rule without a row in `result.design` is not covered and adds a finding `missing_rule` naming `R<N>` and
  its sentence.
- Each rule row in `result.design` that is not in `agreed.design` is not covered and adds a finding `unknown_rule`.

### `examples`

- `expected` is the number of agreed examples. A design with 0 examples gives `expected 0`: when `finds` is `0`,
  `checkreport_judge` judges it as `did not say`; when `finds` is greater than `0`, `checkreport_judge` judges it as
  `finds`.
- The `from` digest in `result.design` must equal the SHA-256 of `agreed.design`; otherwise a finding `wrong_from` is
  recorded.
- Up to 64 `rule` rows from `result.design` are copied into the report.
- Each line in `examples.txt` must be LF-terminated and match `X<N> passed`, `X<N> failed`, or `X<N> not run` with `N`
  from `1` to `9999` and no leading zero.
- A line for an agreed example seen for the first time adds `1` to `covered` and is copied into the report; `failed` also
  adds a finding `example_failed`; `not run` counts as covered and adds no finding.
- An unknown or unterminated line adds finding `bad_line`, a repeated example number adds finding `example_twice` (keeping
  the first entry), and an example not in `agreed.design` adds finding `unknown_example` (not counted in `covered`).

## Output writing

`OUT` is written to a temporary file beside it (`<dir>/.<leaf>.<pid>.tmp`), opened with `O_CREAT|O_EXCL|O_NOFOLLOW`,
written completely, synced with `fsync`, closed, renamed over `OUT`, and the parent directory is synced with `fsync`.
Once `OUT` is validated and its parent directory is opened, if any step fails, the temporary file (if created) and `OUT` are
removed (best effort) and `designstep` exits `2`.

Paths ending with `/`, `/.`, or `/..`, or equal to `.` or `..`, are refused.

## Limits

| Limit | Value |
|---|---|
| Input file size | 65,536 bytes each (`DESIGNFORM_BYTES`) |
| Rules / examples in report | 64 / 32 (`CHECKREPORT_RULE_MAX` / `CHECKREPORT_EXAMPLE_MAX`) |
| Find lines stored in report | 64 (`CHECKREPORT_FIND_MAX`; total count still recorded in `finds`) |
| Report size | 262,144 bytes (`CHECKREPORT_BYTES`) |
| Diagnostic `find` text | 200 bytes (UTF-8 safe, no controls) |
| Input file path (`IN/<name>`) | 511 bytes (`IN` at most 497 bytes without trailing `/`, or 498 with trailing `/`) |
| Output path (`OUT`) | 511 bytes |
| Output file name | 220 bytes |

## What it does not do

- Does not implement `design`, `empty`, or `drawing`.
- Does not start `designcheck`, `designstub`, `designtests`, `rulerows`, `rulelist`, `tools/guard`, or `tools/mockup/run.sh`.
- Does not read a source tree (`TREE` argument is omitted). So the word `checked` of `result.design` is believed: a rule
  that names a test which does not exist, or which failed, is no finding here.
- Does not run a box, store reports, or use the network.
