# tools/lake/milestone

For each milestone two answers out of the lake: when it was used first, and when it was done. "Done" is computed here and not an opinion:
the answer is "no", or "yes" with the day and the row that proves it.

```
python3 -I -B tools/lake/milestone/milestone.py FILE
```

DuckDB comes through `uv`, offline, as in `../tables`; `LAKE_UV` names another `uv`.

## FILE

A private TOML file outside the repository. An unknown word, a missing one or a wrong value ends the program before anything is asked.

```toml
lake = "~/invented/lake.conf"
state = "~/invented/milestones.json"

[[milestone]]
name = "warehouse"

[milestone.first]
says = "An agent asked the lake for the first time."
asks = "SELECT time, id FROM commands WHERE kind = 'lake ask' ORDER BY time, id LIMIT 1"
without = [{ table = "commands", time = 2026-01-01T00:00:00, id = "near", kind = "lake import" }]
planted = [{ table = "commands", time = 2026-01-02T00:00:00, id = "p1", kind = "lake ask" }]

[milestone.done]
says = "An agent asked the lake on a second day."
asks = "SELECT min(time) AS time, day FROM (SELECT time, time::DATE AS day FROM commands WHERE kind = 'lake ask') GROUP BY day ORDER BY day LIMIT 1 OFFSET 1"
without = [
  { table = "commands", time = 2026-01-02T08:00:00, id = "p1", kind = "lake ask" },
  { table = "commands", time = 2026-01-02T09:00:00, id = "p2", kind = "lake ask" },
]
planted = [{ table = "commands", time = 2026-01-03T08:00:00, id = "p3", kind = "lake ask" }]
```

| Word | What |
|---|---|
| `lake` | the configuration of `../tables`; a whole path, or one that begins with `~` |
| `state` | where proofs and answers are kept, with mode 0600; a path like `lake` |
| `name` | small letters, digits and `-`, at most 40, each name once |
| `says` | one sentence on one line |
| `asks` | one `SELECT` over the tables of the lake, never over files. Its first column is the time of the event, in UTC and without a zone, or a date. No row is "no"; of several rows the first counts |
| `without` | rows that are near the event but are not it |
| `planted` | rows that are the event. The "yes" is asked over both lists together |

A row has `table`, `time` and any columns of that table, but never `machine`: the program writes `planted` there, that is the mark.

## Answers

One line for each question, six words with tabs: the name, `first` or `done`, the word, the day or `-`, the sentence, and as JSON the row or
the reason, `-` for a plain `no`.

| Word | Meaning |
|---|---|
| `yes`, `no` | the answer |
| `gone` | it was "yes" on an earlier run, and that row is not there now; the old day and row are named |
| `planted` | only planted rows say yes; refused |
| `never-no`, `never-yes` | the question said yes without the event, or no with it; it does not count |
| `failed` | the question has an error, a table is missing, or the first column is no time. This is never a "no" |

| Exit code | Meaning |
|---|---|
| 0 | every answer is `yes` or `no` |
| 1 | usage |
| 2 | FILE, the state or the lake cannot be used; nothing is changed |
| 3 | at least one answer is another word |
| 6 | DuckDB does not start, or the state cannot be written |

## To know

- **A question counts only after both proofs.** They are made in empty tables in memory, never on the lake, and stored under the digest of
  `asks`, `without` and `planted`. When one of these changes, the same run makes new ones. The sentence may change freely.
- **Choose `without` well**: the closest thing that is not the event, such as two flights in place of three. The program cannot see whether
  a row has anything to do with it.
- **Ask for a row that stays the same**: `ORDER BY time, id LIMIT 1`, never the newest one. A time that moves forward, also within one day,
  is `gone`. An earlier row that comes late takes the place of the stored one. Two rows with the very same time are not told apart.
- `min(time)` without a group gives a row also when there is no event; its empty time is `failed`. Use `ORDER BY` or `HAVING`.
- **`gone` stays until the row is back.** A file of the lake is missing, or the question changed its meaning. To take the answer back, remove
  the whole `first` or `done` from the state by hand. A damaged state is refused, never taken for an empty one.
- Answers are kept under the name of the milestone: one with a new name, or one that is no longer in FILE, is not compared with the old.
- **Planted rows in the real lake**, such as a trial of a guard, need `planted` as `machine`. No real machine may have this name.
- A question cannot ask for a machine: in the trial every row has the same one. `answers` has no column `machine` and cannot be asked.
- In the trial every name is a table of its own: plant rows for `failed_jobs` in `failed_jobs`, not in `jobs`.
- The output and the state hold rows of the lake: keep both private.
- It has no time limit for a question, and two runs at once on one state are not prevented: the later one wins.

It does not plan, notify or choose milestones.

## Tests

CI does not run them: `python3 -B tools/lake/milestone/tests/test_milestone.py -v`
