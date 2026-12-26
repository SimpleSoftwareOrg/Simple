# tools/lake/slower

Says which builds and tests became much slower than in the week before.

```
python3 -I -B tools/lake/slower/slower.py CONFIG [--at TIME]
```
`CONFIG` is the configuration of `../tables`. `TIME` (`2026-01-02T03:04:05Z`) looks back; later rows do not count.
Output is one `alarmline` look (`lib/fmt/alarmline`) on standard output.

| Exit | Meaning |
|---|---|
| 0 | the look is written, also an empty one |
| 1 | wrong call or wrong `TIME` |
| 2 | the configuration or the lake cannot be used, or a table is missing |
| 3 | no build at all in the last 24 hours: no look is written |
| 6 | DuckDB does not start through `uv`, offline |

## Rules

1. **Runs that count** (`slower.sql`): tests are `actions` with `category` `ctest_results` or `fuzz_run`, `exit` 0, a known `target` and `ran_us` (used instead of `duration_us`, which holds waiting). Builds are `builds` with `success`, a known `command` and `duration_us`, grouped by `command`, time `duration_us`. Only kinds `local`, `remote`, `local_worker` count (no cache); a build counts when at least one of its actions before `now` was one.
2. **Where**: `machine`, or "a machine without a name" when empty. Tests of kind `remote` share one place, `remote`.
3. **Windows**: new is `[now - 24 h, now)`, old is `[now - 8 days, now - 24 h)`, by run start.
4. **Slower at one place**: at least 10 runs in both windows, new median >= 1.5 times old, and at least 10 s more (all ends included).
5. **Alarm**: slower at two or more places, or at the only place that ran it in the 8 days.
6. **Everything**: when at least 3 tests alarm and they are more than a quarter of the judged tests, emit only one `all-slower` alarm (subject `all tests`), no single test or build alarms. Exactly a quarter is not more.
7. **Shown values**: of the slow places, the one with the most new runs (ties: last name). `SINCE` is the start of the UTC day it first became slow walking back from today against the same old median; for `all-slower`, the day more than a quarter was first slow.
8. **Limit**: at most 40 lines, builds first, then tests, largest growth first. Overflow becomes one line `more tests` with the count.

Example output (`\t` is a tab):
```
look-1\tslower\t1699963200000\t1
alarm-1\ttest-slower\troot//lib:one\t1699920000000\t\t\troot//lib:one became slower\tMiddle of the last 24 hours 150.0 s, of the 7 days before 100.0 s. 10 and 10 runs on a.
```
Kinds are `build-slower` (subject `buck2 <command>`), `test-slower`, and `all-slower` (subject `all tests`). Extra slow places append ` Slower on N more.`. Signs outside printable ASCII become `?` first; if the resulting name (`buck2 <command>` for builds) is over 64 bytes, the subject becomes 8 hex signs of the raw name's SHA-256 (for builds, `command` without `buck2 `), `~`, and its last 55 bytes, and words end with ` Whole name: ...` (its first 200 bytes).

## Limits

- After about four days the slow runs are the middle of the old time too, and the alarm goes away by itself: it says *became slower*, not *is slow*.
- The tables do not say with which settings a test was built. Release and sanitizer runs of one test are one row of times; when their shares change much, that can raise a false alarm.
- `remote` is one place, however many machines the farm has.
- The builds of one command are very different; the middle of ten hides that only in part.
- The words hold two times that move, so a look differs from the one before nearly each time: ask once an hour, not once a minute.

## Tests

CI does not run these tests; run them by hand: `python3 -B tools/lake/slower/tests/test_slower.py -v`

| Rule | Test |
|---|---|
| single slower test and exact output | `test_a_slower_test_is_one_line` |
| busy machine is not an alarm | `test_a_busy_machine_is_no_slow_test` |
| farm runs share `remote` | `test_the_farm_is_one_machine` |
| cached runs excluded | `test_a_cached_run_is_no_fast_run` |
| 10 runs needed, not 9 | `test_ten_runs_and_not_nine` |
| 1.5x and +10 s borders | `test_half_as_long_again_and_ten_seconds` |
| inclusive start, exclusive end | `test_the_ends_of_the_two_times` |
| failed, unknown, null, other categories | `test_failed_and_unknown_runs_do_not_count`, `test_null_fields_do_not_count` |
| builds judged by command | `test_builds_are_judged_by_their_command`, `test_future_actions_do_not_count` |
| >1/4 and >=3 tests -> one alarm | `test_everything_slower_is_one_alarm` |
| first slow UTC day | `test_the_first_slow_day`, `test_submillisecond_end_of_day_stays_on_its_day` |
| subject shortened to 64 bytes | `test_a_long_name_has_a_short_subject`, `test_long_and_non_ascii_names` |
| cap of 40 lines plus overflow | `test_forty_lines_and_the_rest` |
| missing fresh build, tables, config, time | `test_without_builds_there_is_no_look` |
| `--at TIME` looks back | `test_looking_back` |
| output matches `alarmline` form | `test_the_form_is_that_of_alarmline` |
