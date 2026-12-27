# lib/fmt/findingform

The form in which a reader states a verdict about a change: writer, reader, judge and short text. Pure: no files, no allocation, no state.

- `findingform_write` appends a reading in canonical line order. It refuses what the reader refuses and leaves the buffer unchanged.
- `findingform_read` fills caller storage (about 4 KB, static memory). Paths and reasons point into the input text. On refusal, the form is zeroed and `refusal` names the reason and line from 1 (0 for `NO_TEXT` and `TOO_LONG`).
- `findingform_judge` returns `approved`, `must repair`, `other change` or `did not say` for a `base` and `patch`.
- `findingform_short` appends the `must` findings in order for a whole `repair` reading, at most 2,048 bytes, never cutting a finding in half.

## Example

```
reading 1
base 4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d
patch 3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c
verdict repair
must lib/door/entry.c 12 A ticket that was used gets in a second time after a restart.
note lib/door/README.md 0 The limit of 64 tickets is not named.
end 2
```

## The text

UTF-8, one fact a line, one space between parts, every line ends with `\n`, at most 65,536 bytes. Between `reading 1` and `end N`, lines may appear in any order.

| Line | How often | Rule |
|---|---|---|
| `reading 1` | first | exact version |
| `base HASH` | once | 40 lowercase hex digits, not all zeros |
| `patch HASH` | once | 64 lowercase hex digits, not all zeros |
| `verdict approve\|repair` | once | `approve` forbids `must`; `repair` requires at least one `must` |
| `must PATH LINE WHY` | up to 64 total | PATH 1..255 bytes (relative, no `.`, `..`, empty part, or space), or `-` with LINE 0 |
| `note PATH LINE WHY` | with `must` | LINE 0..4294967295 (no sign, no leading zero); WHY 1..1,000 bytes, no leading or trailing space |
| `end N` | last | N counts `must` and `note` lines |

PATH and WHY reject invalid UTF-8, control signs (including `\n` and `\r`), and hidden or direction-changing signs via `lib/fmt/jutf8`, allowing only emoji variation/joiner sequences.

## Refusals

| Reason | Line named |
|---|---|
| `NO_TEXT`, `TOO_LONG` | 0 |
| `CUT` | unfinished line, or line after the last |
| `BAD_VERSION` | 1 |
| `MISSING`, `BAD_COUNT` | `end` line |
| `AFTER_END` | line after `end` |
| `CONTRADICTION` | `verdict` line |
| `UNKNOWN_WORD`, `BAD_LINE`, `TWICE`, `TOO_MANY` | the line itself |

## Answers of `findingform_judge`

| Answer | When |
|---|---|
| `DID_NOT_SAY` | form not `whole`; or both match and verdict not `approve` or `repair` |
| `OTHER_CHANGE` | `whole`, and `base` or `patch` differs by any byte |
| `APPROVED` | `whole`, both match, verdict `approve` |
| `MUST_REPAIR` | `whole`, both match, verdict `repair` |

## Short text

Only for a whole `repair` reading; otherwise returns `false` and writes nothing. Starts with `A reader found N thing(s) that must be repaired in this change:`, lists `must` findings in order (`Not in a file:` for `-`, no `line` for 0), and appends a trailing count line when any `must` or `note` is omitted. Stops at the first `must` that would leave no room for the trailing line within 2,048 bytes.

## What it does not do

It does not know whether a finding is true, whether the file or the line exists, whether the reader read everything, or who the reader was. Paths are checked by form only; callers that open a path must check it again.
