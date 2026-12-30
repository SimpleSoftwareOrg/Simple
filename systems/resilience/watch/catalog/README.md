# resilience.watch catalog

The catalog of the `watch` subsystem of the `resilience` system (scope 1, kinds from 4096). It has no entries of its own: it lists all 19 of
`lib/mod/resilience/catalog` and both of `lib/mod/clock/catalog`, and so gives them their numbers. What the entries mean, who sends and reads them and how
often they come stands there.

| Kind | Constant | Entry |
|---|---|---|
| 4096 | `RESILIENCE_WATCH_MACHINE_SEEN` | `resilience.machine_seen` |
| 4097 | `RESILIENCE_WATCH_LIST_SEEN` | `resilience.list_seen` |
| 4098 | `RESILIENCE_WATCH_COPY_SEEN` | `resilience.copy_seen` |
| 4099 | `RESILIENCE_WATCH_TAIL_ASIDE` | `resilience.tail_aside` |
| 4100 | `RESILIENCE_WATCH_ACT_UNKNOWN` | `resilience.act_unknown` |
| 4101 | `RESILIENCE_WATCH_EVENT_ASIDE` | `resilience.event_aside` |
| 4102 | `RESILIENCE_WATCH_FILE_MISSING` | `resilience.file_missing` |
| 4103 | `RESILIENCE_WATCH_FILES_SEEN` | `resilience.files_seen` |
| 4104 | `RESILIENCE_WATCH_WAY_SEEN` | `resilience.way_seen` |
| 4105 | `RESILIENCE_WATCH_OUTSIDE_SEEN` | `resilience.outside_seen` |
| 4106 | `RESILIENCE_WATCH_RESTART_ASKED` | `resilience.restart_asked` |
| 4107 | `RESILIENCE_WATCH_MACHINE_BUSY` | `resilience.machine_busy` |
| 4108 | `RESILIENCE_WATCH_HOLD_RESTART` | `resilience.hold_restart` |
| 4109 | `RESILIENCE_WATCH_EMPTY_MACHINE` | `resilience.empty_machine` |
| 4110 | `RESILIENCE_WATCH_RESTART_NOW` | `resilience.restart_now` |
| 4111 | `RESILIENCE_WATCH_RESTART_DONE` | `resilience.restart_done` |
| 4112 | `RESILIENCE_WATCH_HAND_OVER` | `resilience.hand_over` |
| 4113 | `RESILIENCE_WATCH_WARNED` | `resilience.warned` |
| 4114 | `RESILIENCE_WATCH_OVER` | `resilience.over` |
| 4115 | `RESILIENCE_WATCH_CLOCK_TICK` | `clock.tick` |
| 4116 | `RESILIENCE_WATCH_CLOCK_WAKE` | `clock.wake` |

These numbers stand in every event file with this system. A new entry goes to the end; no line here ever moves or goes away. No application has this
subsystem yet; its modules come with #1340, #1341 and #1342.

`watch.lock` is the output of `python3 -I -B tools/evlock.py --root . write systems/resilience/watch/catalog`. `tests/watch_lock_test.c` checks the layout and the
lock, `tests/watch_rows_test.c` every number above.
