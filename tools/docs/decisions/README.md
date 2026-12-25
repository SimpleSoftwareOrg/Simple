# tools/docs/decisions

Each row of a table of decisions as one thing for the text index, with who decided, when, and what replaced it.

```
python3 -I -B tools/docs/decisions/decisions.py CONFIG [--dry]
```

Only Python's standard library is used. Markdown files are never changed. Blank lines and `#` lines in `CONFIG` are left out.

| Line | Meaning |
|---|---|
| `out FOLDER` | once; made with mode 0700, another mode is refused. A folder of its own |
| `table PROJECT FILE` | one or more. `PROJECT`: 1 to 64 of letters, digits, `_`, `-`, `.`, not starting with `.`, not `lock`, each once. `FILE` may hold spaces; whole path at most 280 bytes |

`--dry` makes no folder, takes no lock and writes nothing; it prints each decision and each uncertain word.

## Output

`out/lock`, `out/PROJECT/decisions.things.jsonl` in file order, and `out/PROJECT/about.json` (`{"source": "decisions-PROJECT", "read_ms": TIME}`, written on every good run). `decisions.things.jsonl` is rewritten only when its bytes change.

| Field | Content |
|---|---|
| `id`, `kind`, `project` | `PROJECT-D12` (also `PROJECT-D2a`; `D5` and `5` are the same), `decision`, `PROJECT` |
| `title` | `Decision` without marks, one line, at most 200 bytes (never cut inside a character); `(no words)` if empty |
| `time_ms` | midnight UTC of the day; omitted when there is none |
| `state`, `replaced_by` | `replaced` and the newer id; else `current` with no `replaced_by` |
| `link`, `author` | `WHOLE PATH:LINE`; `owner` when `By` without marks starts with `Owner`, else `agent` |
| `text` | `NAME: CELL` per column, marks kept (a bar behind a backslash becomes a plain bar), then `changed by PROJECT-D12` for each row that changes it |

## Rules

A table counts when its second line is a rule (`|---|:-:|`), its first column is `#` and another is `Decision` (both without marks). Code fences (`` ``` `` or `~~~`) are skipped while keeping line numbers. Cells split on unescaped `|`; extra cells are a fault. Numbers are optional `D`, 1 to 9999 without leading zero, optional lowercase letter; duplicates across the file are a fault with both lines.

Marks removed in titles and before matching words: `**`, `~~`, `` ` ``, single `*` around a word, and links become their text. Days are `24 December 2026` or `2026-12-24` from 1970 on: nearest heading above with a day, else first day in the file, else none.

| Words | Effect |
|---|---|
| `reverses 5`, `replaces 5` | at start or after `. ` `; ` `(`, followed by end or `.` `;` `)` with blank/end; 5 in file: sets `replaced` and `replaced_by`. Last row wins |
| `changes 15 for WORDS only` | same start/end, no `.` or `;` in `WORDS`: appends `changed by` to text; state stays |
| any other `reverses`, `replaces`, or `changes` with a digit later in the sentence | listed with line as not certain; changes nothing |

So `replaces 5 lamps`, `replaces 5, 6 and 7`, `never replaces 5` and `replaces 99` change nothing. A comma or colon beside the words is never certain (`Replaces 5, but only in winter`, `Replaces 5: only the lamps`, `Rejected: replaces 5`). A cycle or self-replacement (R2) fails the file and writes nothing.

## Notes

- **How to write a row so that it counts:** `Replaces 5.` or `Reverses 5.` as a sentence of its own, one number each, no comma and no colon beside it. A limit (`but only in winter`) belongs into the same sentence, then a person is asked; behind a `.` or `;` or outside the brackets it is not seen, and the older one counts as replaced. Run `--dry` after writing: it lists what was not certain.
- A bar inside a cell needs a backslash.
- A table `#`, `Decision`, `Recommendation` counts too: the program cannot see that nothing is decided yet. Do not name such a file.
- **It does not judge who may replace whom:** a row of an agent that says `Replaces 5` counts also when 5 is the owner's.
- The files are private like the index and are not cleaned here; the index takes keys and addresses out.

## Exit codes

| Code | Meaning |
|---|---|
| 0, 1, 2, 3 | done; wrong call; wrong config (with line number); `out` cannot be used |
| 4 | file unreadable, not UTF-8, over 1,000,000 bytes, no decision table, or rule fault; nothing written for it, other files still run |
| 7 | another run holds the lock; nothing changed |

## Tests

`python3 -I -B tools/docs/decisions/tests/test_decisions.py -v`. CI does not run them.
