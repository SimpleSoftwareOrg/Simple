# tools/daysums

Adds up one closed day: one line for each machine and one for each account.

```
python3 -I -B tools/daysums/daysums.py SETTINGS DAY [--send]
```

`DAY` is `2026-01-02` or `yesterday`, in the time zone of the settings. Without `--send` the lines go to stdout; with it they go to the stdin of `send`, and nothing is printed. Python's standard library only.

| Exit | When |
|---|---|
| 0 | done; missing minutes are no fault |
| 1 | wrong call, wrong day |
| 2 | unreadable settings, unknown word or wrong value; `--send` without `send` |
| 3 | missing or damaged source; all lines are still written, its figures empty, stderr names it. Also when `usage-report` or `usage-gaps` refuses a table (their codes 2 and 3) |
| 4 | the day is not over |
| 6 | `usage-report` or `usage-gaps` did not start, took over 10 minutes or ended with another code: no line is written. Or `send` did not end with 0 |

## Settings

Private TOML file outside the repository (invented example):

```toml
zone = "Europe/Berlin"
state = "~/invented/usage"
programs = "~/invented/programs"
goals = "~/invented/figures/goals.tsv"
send = ["/usr/bin/env", "cat"]
[[machine]]
number = 3
name = "barn"
folder = "~/invented/barn"
[[account]]
number = 7
name = "nora"
window = "seven_day"
```

`zone` is needed; `state` and `programs` are needed with an account. `goals` is a tab-separated table with header `account`, `goal_percent`, `off_points`. Numbers are 1 to 2^63 - 1, names 1 to 32 printable signs without spaces, both unique within their kind. Windows are weekly (`seven_day`, `seven_day_...`, `seven_day:...`, `...-weekly`) and hold only printable ASCII: a tab or another sign ends with 2 before anything is sent.

## Lines

Tabs between columns, one line feed after each, machines first in settings order. Empty means unknown, never 0.

- `machine-1` (12 columns): `mark`, `day`, `number`, `name`, `missing` (minutes without a usable line, rounded down), `had`, `ours`, `others`, `free` (processor seconds, each rounded down), `memory` (highest `mem_size - mem_free`, KiB), `disk0`, `disk1` (lowest free space, KiB).
- `account-1` (16 columns): `mark`, `day`, `number`, `name`, `missing` (minutes in stretches over an hour without a sample), `window`, `used` (millionths, sum of rises), `share`, `share_ms`, `goal` (millionths, wanted at end of week), `in`, `out` (`fresh + cache_read + write_5m + write_1h`, `out_text + out_think`), `price` (list micro-dollars), `unpriced`, `partial`, `unexplained` (millionths without a counted answer).

## Rules and notes

- Missing minutes are said and never filled up. A sum with missing minutes is what was seen, not what was.
- Ours is only what runs below the control groups that `hwmeter` was given.
- `used` adds up the rises from one sample to the next, so a stretch without samples inside the day is counted too. Only when the limit started again in it, what was used between the last sample and the restart is lost. With fewer than two samples `used` is empty.
- The first rise begins at the last sample of the hour before midnight, so `used` can hold up to an hour of use from before the day. Without a sample in that hour, what was used up to the first sample of the day is not in `used`. What was used after the last sample of the day is not in it either.
- `unexplained` is a lower bound (`tools/lake/usage/gap`).
- Run `usage.py` first: this program reads its tables and never starts it. A day that is asked for again later can have more, when more was collected meanwhile.
- Built for 07:30 local time, for the day before, so that the report at 08:00 has the figures. Who starts it is a private service.
- The small folders are made where `TMPDIR` says. They hold ids and counts, no text.

## Tests

CI does not run these Python tests. Run from the repository root (`USAGE_PROGRAMS` names the folder of the two built programs; without it three tests are skipped):

```
python3 -I -B -m unittest discover -s tools/daysums/tests -v
```

| Rule | Test |
|---|---|
| Whole day, 23/25h DST days | `test_a_whole_day_of_a_machine`, `test_days_with_23_and_25_hours` |
| Missing hours, holes, bounds, overlaps, broken lines | `test_missing_hours_are_said_and_not_filled`, `test_a_line_with_a_hole_counts_as_missing`, `test_the_ends_of_the_day`, `test_two_meters_do_not_count_twice`, `test_broken_lines_are_left_out` |
| Sums, min lines, `hwline` places | `test_the_sum_of_ours_others_and_free_is_what_it_had`, `test_memory_and_disk_come_from_the_min_lines`, `test_the_places_are_those_of_hwline` |
| Account day, filtering, unknown vs zero, sample gaps | `test_the_day_of_an_account`, `test_only_the_day_reaches_the_programs`, `test_not_known_is_empty`, `test_stretches_without_samples` |
| Lost sources, determinism, `--send`, day closed, validation | `test_a_lost_source_does_not_hide_the_others`, `test_damaged_limits_are_reported_as_missing`, `test_a_table_that_a_program_refuses_is_a_lost_source`, `test_a_program_that_fails_ends_the_run`, `test_twice_is_the_same`, `test_the_lines_are_handed_over`, `test_the_day_must_be_over`, `test_wrong_words`, `test_twenty_digit_uint64_values` |
| Real `usage-report` and `usage-gaps` | `test_with_the_real_programs`, `test_which_rises_are_used_with_the_real_programs`, `test_damaged_tables_with_the_real_programs` |
| Windows of printable ASCII only | `test_a_window_outside_of_printable_ascii_is_refused`, `test_a_weekly_window_of_printable_ascii_is_taken` |
