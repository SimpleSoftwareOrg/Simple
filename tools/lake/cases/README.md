# tools/lake/cases

`case_trail.py` lists the full trail of one incident case from the event log, offline: every change, every view and every
refused call that names the case, oldest first. `get_case_audit` holds only the newest rows (`cases.audit`); this reads the
log itself, so it works for a case of any age, for an erased case too.

## How to run it

Run it on a backup copy of the event file, never on the live file itself. **The rows and the output are confidential**:
they say who is in a case and who looked at it, with `--texts` also what was written. Keep them on an encrypted or
private disk, give them only to the owners, and delete them after use.

```
gate/tools/buck2 build //tools/lake/print:lakeprint --target-platforms toolchains//:linux_release --show-full-output
: > empty-marks
lakeprint events.raw empty-marks > rows.txt
python3 -I -B tools/lake/cases/case_trail.py --number 2026001 < rows.txt
```

Give the case number with `--number` (2026-001 is `2026001`), or the case id alone. `--texts` adds the titles, descriptions, entries, results and
reasons. Without it no text is printed.

## What a line says

The record's own time in UTC, its `seq` in House, the kind and every field by name, as `cases_catalog.h` defines them. A
view also shows its action and outcome in words. `person`, `editor`, `recorder` and `assignee` are person numbers of the
people directory, not names. The records of a file (`upload_opened`, `media_set`, `media_seen`) are listed when the file
belongs to the case; `type`, `act` and `why` are the numbers of `cases_catalog.h`. `rights_changed` is listed when it
names the case, not when it is for all.

## Limits

- `lakeprint` never prints the last group of the file, so the newest step may be missing. Take the copy after the server has
  written something newer than the call you look for.
- A call that was turned down is listed under the case id it recorded. Calls that recorded no case (lists, searches,
  some malformed calls) are not part of one case's trail.
- `cases.person_set` (a profile) names no case and is not listed; the profiles of a case are in its `person_role` and
  `outcome_set` lines.
- Rows that an older `lakeprint` printed have one field less and are refused: print them again.

Exit 0: printed. Exit 1: usage. Exit 2: the rows are incomplete or damaged, or no single case has the number; nothing is
printed. An unfinished `lakeprint` run has no marks at its end and is refused.

## Tests

`tests/test_case_trail.py`, from the repository root: `python3 -I -B tools/lake/cases/tests/test_case_trail.py`. One test
compares every layout's size with the assertion in `cases_catalog.h`.
