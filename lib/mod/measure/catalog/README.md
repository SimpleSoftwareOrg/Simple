# measure library catalog

The `measure` library catalog (`EV_SCOPE_LIBRARY`): what programs, machines and screens measure. The entries have the form of every other
event, but they never enter the raw event file of an application; [docs/measurements.md](../../../../docs/measurements.md) has the rules
and how long each is kept. The catalog defines no kind numbers. Every entry is external and only recorded.

| Index | Entry | Fixed part | Tail (most) | Says |
|---|---|---|---|---|
| 0 | `measure.source` | 64 | text, 64 | who measures: machine, program, version, start |
| 1 | `measure.machine` | 32 | records of 8 bytes, 424 | one line of `lib/fmt/hwline` |
| 2 | `measure.step` | 64 | - | one step of a system, or the sum of many short ones |
| 3 | `measure.wire` | 56 | - | a line was received or sent on a connection |
| 4 | `measure.tap` | 72 | text, 160 | one tap and its times on the device |
| 5 | `measure.visit` | 48 | text, 32 | a session of a screen begins or ends |
| 6 | `measure.seen` | 32 | text, 160 | an element was visible, or was used |
| 7 | `measure.trouble` | 32 | text, 160 | a ghost tap, or a form broken off |
| 8 | `measure.count` | 32 | text, 32 | a counted figure of a program |
| 9 | `measure.lost` | 24 | - | measurements were dropped |
| 10 | `measure.closed` | 16 | - | last record of a file |

## Meaning of the fields

- **Head:** `time_us` is the clock of the source, `cause` is 0. The time of `visit`, `seen` and `trouble` is a whole minute.
- **`source`**, the first field of every entry: the number that a `measure.source` gave. The program's version, machine and start are only
  there. A program that speaks for several versions gives each a number of its own.
- **`source`:** the text is the name of the program. `starts` counts its starts from 1. A `version` of zeros is not known. `clock_us` is the
  clock of `step.begin_us` and `wire.at_us`, read at the time in the head: so these two can be turned into a time of day.
- **`machine`:** the time in the head is `at_ms` times 1000, because the head holds microseconds; `span_ms`, `seen` and `fold`
  are those of the line. Bit n of `known` is column n of `hwline_column`. The tail has one figure for each set bit, from the lowest bit up,
  and `count` is their number: an unknown column has no figure and is never 0. The label of the machine is not in the record; `machine` of
  the source stands for it.
- **`step`:** `system` counts from 1, as in the raw event file. `seq` is that of the input. `work_us` is the time in the step, `wait_us` from its
  end until it was stored. A sum has `seq` 0 and `steps` above 1: the times are added up, `longest_us` is the longest step, `begin_us` the
  begin of the first one. For a single step (`steps` 1) `longest_us` equals `work_us`. `refused` counts refused steps.
- **`wire`:** `line` counts the lines of a connection from 1, each `way` for itself. `connection` is the number that the events of `system`
  hold. `press_number` 0: no press stood in the line.
- **`tap`:** `press_session` and `press_number` are the two halves of the press number in an action. The four times count from finger down on
  the clock of the device, at most 10 minutes; -1 (`MEASURE_NOT_HAPPENED`) is "did not happen". An empty element: nothing was hit.
- **`visit`:** `visit` is a random number for one session, `mark` a mark for one person and one day, 0 for none. `role` is a number of the
  application, 0 is not known. The window size is in tens, so an exact one cannot be stored. `length_s` stands in the end and stops at
  one day.
- **`seen`** and **`trouble`:** `place` is the order in the visit, from 1. An empty element in `seen` is the screen itself. `touched` is the
  number of fields touched in a form that was broken off, 255 for more, and 0 for a tap.
- **`count`:** `cases` of `total` since the last record of this name, in `span_ms`. `span_ms` 0 is not known; `cases` 0 means that none happened.
- **`lost`:** `dropped` since the last such record, `total` since the start of the program, so a `lost` that is lost itself does no harm.
- **`closed`:** `records` of the file before this one.

`lib/rt/evcat` checks each range. It cannot check one field against another: that `count` of `machine` is the number of set bits, or that a
time in the head is a whole minute, is for the writer to hold and for the reader to refuse.

## Files

`measure.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/measure/catalog`. The command only prints the lock;
the output has to be redirected into the file. `tests/measure_lock_test.c` checks it against the catalog, `tests/measure_rows_test.c` every
row, size and code, `tests/measure_payload_test.c` the smallest and the largest record of each entry, each range at its edges and each
reserved field, `tests/measure_machine_test.c` the 53 columns, `tests/measure_groups_test.c` rule R3.
