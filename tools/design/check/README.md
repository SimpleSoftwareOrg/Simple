# tools/design/check

Checks a folder of `*.design` files (`lib/fmt/designform`) before any code is written. It runs `designfit`, `designpath`,
and `relplan_after`/`relplan_check` over the whole folder together. Static memory only: no allocation, no network, no
files written.

## Usage

```sh
designcheck [--json] [--rules] [--tree] [--order] [--figures NAME,NAME] FOLDER
```

| Flag | Output |
|---|---|
| (none) | One line per finding (`FILE:LINE: RULE: SENTENCE`), then a table of parts, events, examples, rules without an example, and modules that no example passes. An event counts when an `in`, `out` or `event` line of a design names it. |
| `--json` | Only the findings, as JSON lines (`{"file":...,"line":...,"rule":...,"message":...}`). |
| `--rules` | Only agreed rules as JSON lines (`{"file":...,"part":...,"line":...,"rule":...,"text":...,"examples":[...]}`). |
| `--tree` | The list of parts in `kind tree` form of `designform`, with each file's SHA-256 hash and the combined `one person` answer. Printed only when there is no finding. |
| `--order` | Build order from the last level to the root, plus the one high-risk leaf that may start early. |
| `--figures` | Comma-separated list of error figure names counted by the application, passed to `relplan_check`. |

Exit codes: `0` no finding, `1` findings, `2` no answer, and stderr says why:

- a folder or file cannot be read: `FILE:LINE: REASON: SENTENCE`, line 0 when it is not about one line;
- the folder is above a limit of a table (`too_many`): a line that does not fit, and the limit in words;
- `--tree` or `--order` has no design, or `--tree` has more than one root;
- the words of the command are wrong (`usage: ...`);
- the output is above its limit (`output_too_large`, see Limits), or cannot be written.

With findings `--tree` and `--order` print the findings to stderr instead.

## Checks

- Every `*.design` file must parse as `kind design` or `kind analysis` (at most 64 files, 65,536 bytes each).
- Empty folders, a 65th file, symlinks, unreadable files, a folder that cannot be listed to its end, and wrong kinds
  exit `2`.
- All 11 `designfit` rules are checked across the full tree (`OWN_ANCESTOR`, `EMPTY`, `LAST_WITH_CHILDREN`, `UPPER_OUTSIDE`,
  `NO_SENDER`, `NO_RECEIVER`, `NO_CHILD_TAKES`, `NO_CHILD_SENDS`, `OTHER_LAYOUT`, `SECOND_SENDER`, `RING`).
- Duplicate part names, missing children, two parents for one child, and `one person unknown` are findings.
- A part without a `child` line in any design, whose name puts it below another part (`door.entry` below `door`), is the
  finding `unlisted_child`. The other rules then take it as a child of that part.
- Analysis `release` lines are joined with `step shadow` and `step person` (or `step copy` when `one person no`) via
  `relplan_after`, then checked against `--figures` via `relplan_check`. `step shadow`, `step person`, or `step copy`
  in a request is a finding with its line in the analysis file.
- Examples are followed with `designpath_follow` and gaps are reported with `designpath_find_gaps`.
- For `--tree`, one `one person no REASON` in any design or analysis makes the whole tree `one person no REASON`.
- Control bytes (`0x00`..`0x1f`, `0x7f`) and UTF-8 C1 controls (`0xC2 0x80`..`0x9F`) from filenames or file text are
  printed as spaces so input cannot alter the terminal.

## Which line a finding names

| Rule | Line |
|---|---|
| `no_sender`, `no_receiver`, `other_layout` | the `in` or `out` line that breaks the rule. Each line with an unknown partner is a finding of its own |
| `no_child_takes`, `no_child_sends` | the `in` or `out` line that no child serves. Several unknown partners of one event are one finding with the first line |
| `second_sender` | the first `out` line of the event in the part that sends it too |
| `ring` | the `on` line that gives the event again, in one part of the ring |
| `own_ancestor` | one `child` line of the circle, also when it stands in another file |
| `last_with_children`, `upper_outside` | the `module` line, the first `outside` line |
| `empty`, `unlisted_child`, `duplicate_part` | the `name` line |

## Limits

| Limit | Value |
|---|---|
| Design files | 64 |
| Bytes per file | 65,536 |
| Findings printed | 256 in all, of them at most 64 that `designfit` names |
| Bytes of output | 262,143; only `--rules` can get there |
| Bytes of `--tree` | 65,536, the most that `designform_read` takes |
| Bytes of a file name, of a path | 127, 255 |
| `in` and `out` lines | 1,024 |
| Events behind `gives` in `on` lines | 1,024 |
| `event` lines | 1,024 |
| Distinct events | 512 |
| Distinct field names | 512, of `event` lines and examples |
| Distinct event-field pairs | 2,048, of `event` lines |
| Rules | 512 |
| Examples | 512 |
| Events in examples | 2,048 |
| Fields in examples | 8,192 |
| Counted figures | 64 |
| Steps of one example | 1,024 |
| Release lines per analysis | 14; `relplan` has 16 steps, and the beginning takes two |

The limits for the bytes of a file, its name and its path are for one file, that for release lines is for one analysis,
and that for steps is for one example; all others are for the whole folder. `designform` has limits of its own for one
file. Above a limit there is no answer (exit 2), with three exceptions:

- 15 or 16 release lines are a finding (`plan_too_many`, exit 1). With more, `designform` refuses the file (exit 2).
- An example with more steps than its limit is the finding `path_unfinished` (exit 1). It then counts for no module, so
  `modules_without_example` can be too high until that finding is gone.
- Findings above theirs are counted: the table ends with `findings_not_shown: N`, and `--json` with the line
  `{"not_shown":N}`.

## Small example

Save these two files in `door/`:

`door/root.design`:
```
form 1
kind design
name door
goal Let ticket holders in once.
one person yes
in door.scan from scanner
out door.refused to record
on door.scan gives door.refused
event door.scan draft ticket:u64
event door.refused draft ticket:u64
child door.entry
risk low delegates to entry
rule R1 A ticket goes in once.
example X1 for R1
when door.scan ticket=7
then door.refused ticket=7
```

`door/entry.design`:
```
form 1
kind design
name door.entry
goal Check each ticket once.
one person no the ticket list is shared by all doors
in door.scan from door
out door.refused to record
on door.scan gives door.refused
event door.scan draft ticket:u64
event door.refused draft ticket:u64
module systems/door/entry
risk high two doors can scan at once
rule R1 Reject a repeated ticket.
example X1 for R1
when door.scan ticket=7
then door.refused ticket=7
```

Run by hand before handing a design to critics:

```sh
designcheck door
designcheck --rules door
designcheck --tree door
designcheck --order door
```

`designcheck --tree door` outputs `one person no the ticket list is shared by all doors` because `entry.design` said
`no`, and `designcheck --order door` places `door.entry` before `door` and marks `door.entry` as the risky part that may
start early.

## What it does not do

- Does not write files, generate code, or run a server.
- Does not check `card`, `tree`, `set`, or `result` forms.
- Does not verify release property names (only error figure names, as in `relplan_check`).
