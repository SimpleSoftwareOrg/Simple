# tools/hwwarn

Reads the last seven hours of `hwmeter keep` minute files and prints one `alarmline` look listing what is wrong now.

Call: `hwwarn LINES WEAR [SETTINGS]` (`LINES`: `hwmeter keep` folder, `WEAR`: text file, may be missing, `SETTINGS`: optional text file). Look goes to stdout, counts to stderr.

| Exit | Meaning |
|---|---|
| 0 | Look written (including an empty look) |
| 1 | Wrong call |
| 2 | Settings unreadable (>= 65,536 bytes) or invalid line (number reported) |
| 3 | No mean line in the last 5 minutes; no look is written |
| 4 | Folder or file unreadable (a file above 8 MiB counts too) |
| 6 | No clock, or the look cannot be written |

## Input files

Fields use one space; each line ends with `\n`.

Settings (empty lines and `#` skipped; later line wins):
```
floor MACHINE 0|1 GB                 GB 1 to 1000000 (1 GB = 1000000000 bytes)
heat MACHINE processor|disk DEGREES  1 to 150; disk applies to both disks
```

Wear (oldest line first per disk; `-` is unknown; `LABEL` is 1..32 bytes `a-z 0-9 -`; `AT_S` is UTC seconds; a file of 65,536 bytes or more counts as missing, so keep only the last days in it):
```
disk LABEL AT_S USED SPARE SPARE_LEAST ERRORS
```

## Alarms

| Kind | Subject | When |
|---|---|---|
| `disk-fills` | `MACHINE disk 0\|1` | `FILLRULE_FILLS`; `UNTIL` is when no space is left. `fillrule` keeps the warning close above the floor at any pace: so `UNTIL` can be years ahead, and it is empty when nothing is lost any more; the words say so |
| `disk-low` | `MACHINE disk 0\|1` | `FILLRULE_LOW` |
| `processor-hot`, `disk-hot` | `MACHINE processor`, `MACHINE disk 0\|1` | `HARMRULE_HOT` |
| `disk-failing` | `LABEL` | `HARMRULE_FAILING` (spare used up or errors grew twice in 7 days) |
| `disk-wears-out` | `LABEL` | `HARMRULE_WEARS_OUT` (90% or more rated life used) |
| `wear-unknown` | `LABEL YYYY-MM-DD` | neither of the two above, and the newest known used life is older than 2 days or there is none; `MACHINE disks YYYY-MM-DD` if no good line |

## Behaviour

- A look is always the whole list: what is missing in it is over.
- It stores nothing: a start reads seven hours again, so a warning that hangs near its edge can begin anew.
- `SINCE` is the time of the line on which the answer changed. For disk space and heat it lies less than eight hours back; for `disk-failing` and `disk-wears-out` it is a time of the wear file and can be much older. For `wear-unknown` it is the beginning of the UTC day.
- One folder is for one machine; two machines in one folder begin each other anew.
- Wear needs all lines of the last days, because errors are found by growth; a failure that is no longer in the file is forgotten.
- A value that is suddenly missing leaves the last answer. Only a used life that stays unknown for more than two days ends *fine*: then `wear-unknown` comes, also when newer lines without it are there.
- Lines come once a minute, so a look is up to about two minutes behind.
- `SINCE` rounds down to the whole hour and `UNTIL` down to 10 minutes.

## Rules and tests

| Rule | Test |
|---|---|
| calm machine, empty look | `nothing_wrong_is_an_empty_look` |
| filling disk, rounded times | `a_disk_that_fills_is_one_alarm_with_a_time` |
| filling stopped, no time | `a_disk_that_stopped_filling_gets_no_time` |
| filling slowly, a time far ahead | `a_disk_that_fills_slowly_is_not_called_full_soon` |
| low disk without forecast | `a_low_disk_needs_no_forecast` |
| stopped sampler gives exit 3 | `a_sampler_that_stopped_gives_no_look` |
| five minutes of heat | `five_minutes_of_heat_are_an_alarm` |
| broken and future lines | `broken_lines_are_skipped_and_counted`, `lines_of_the_future_do_not_count` |
| window, rename, pages | `the_window_is_seven_hours`, `another_label_begins_anew`, `all_files_of_the_time_are_read` |
| failing folder or huge file | `a_folder_that_fails_gives_no_look` |
| settings and errors | `each_machine_has_its_own`, `each_wrong_line_is_named`, `a_floor_of_our_own_is_used` |
| wear missing, stale, limits | `missing_wear_is_not_fine`, `two_days_and_no_more`, `used_life`, `spare_blocks` |
| errors, old failure, odd, 16 | `growing_errors`, `an_old_failure_stays`, `odd_lines_are_counted`, `sixteen_disks_and_no_more` |
