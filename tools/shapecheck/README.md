# tools/shapecheck

Compares the shape of a fake with the shape of the real service, without keeping any value of an answer.

## Calls and exit codes

```
python3 -I -B tools/shapecheck/shapecheck.py shape FILE... > real.tsv
python3 -I -B tools/shapecheck/shapecheck.py compare REAL FAKE [--meant FILE] [--today YYYY-MM-DD]
```

Exit 0: shape printed, or no difference. Exit 1: a difference, a stale line in `--meant`, or nothing compared. Exit 2: unreadable or broken file (`FILE:LINE: why`), real answers dated after today, or bad usage; nothing on standard output. Standard library only, Python 3.12.

## Three forms (UTF-8, line feed after every line)

Recorded answers: one JSON object per line for one kind of request, with `at` (starts with `YYYY-MM-DD`, UTC), `status` (100 to 599), optional `headers` object and optional `body`, nothing else:

```
{"at":"2026-12-20T10:00:00Z","status":200,"headers":{"Content-Type":"application/json"},"body":{"total":1250}}
```

Shape (tab-separated, ends with line count so a cut file is caught):

```
shape	1
answers	1	2026-12-20	2026-12-20
status	200	1
header	content-type	1
path	/	1	1	object 1
path	/total	1	1	number 1 4..4
end	7
```

A path whose object or list does not stand above it is refused: who takes a path out also takes out all below it, and corrects the number behind `end`.

Meant differences (tab-separated): kind, path as printed (`/total`, `status:429`, `header:x-left`), reason. No empty reason, no line twice.

## Types and differences

| Type | Shape tail |
|---|---|
| `object`, `bool`, `null` | nothing |
| `array` | fewest..most elements |
| `text` | shortest..longest signs, or `words N` (at least 20 texts, at most 8 different ones; no length, no word) |
| `number` | fewest..most digits as written, without sign, point and exponent |

| Kind | Meaning |
|---|---|
| `missing` | only the real side has the path, status or header (topmost only) |
| `invented` | only the fake has the path or header (not status) |
| `type` | sets of types differ (`null` counts as a type) |
| `presence` | always there on one side, only sometimes on the other |
| `length` | longest on one side is more than twice the other plus slack (`text` 8, `number` 2, `array` 8) |

## Limits

- **A shape is not free of facts.** It holds names of fields and headers, status codes, days, counts and lengths. A list keyed by names becomes `*` at the 41st name, or as soon as one name has a space, an `@` inside, a digit in front or another sign that no field has. Forty names that look like fields (`anna`, `boris`) are printed. So a person reads a shape before it leaves the machine.
- The recording itself is full of values: it stays where it was made and is deleted afterwards. This program neither records nor deletes.
- What it does not see: whether whole numbers became fractions; which words a field may hold, or that the fake uses another word; an empty text where the real one never has one; two answers in a wrong order; a name that stands twice in one object (the last one counts); a status that only the fake gives.
- Few answers make a weak shape: `presence` and `length` come from what was recorded.
- Nesting deeper than 64 levels is refused with its line. No error message ever quotes the input.

## Tests

`python3 -B tools/shapecheck/tests/test_shapecheck.py -v`

Not in the hosted checks yet (`.github/ci/tool-tests.sh` runs only `tools/tests`).
