# notices.foryou catalog

The catalog of the subsystem `foryou` of the system `notices` (scope 1, kinds from 4096). It gives library entries their fixed numbers in this
system and has no entry of its own. The numbers are kept for ever: an entry never moves, a new one comes at the end.

| Index | Kind | Entries | For |
|---|---|---|---|
| 0 to 18 | 4096 to 4114 | `notice.raise`, `notice.over`, `notice.answer`, `notice.later`, `notice.habits`, `notice.repaired`, `notice.kept`, `notice.closed`, `notice.refused`, `notice.answered`, `notice.look`, `notice.handed`, `notice.mistaken`, `notice.send_wanted`, `notice.sent`, `notice.figures`, `notice.report_made`, `notice.day_spent`, `notice.kind_held` | everything a list of notices, its answers and its report keep |
| 19 to 20 | 4115 to 4116 | `clock.tick`, `clock.wake` | time: a step, and the wish to be woken |
| 21 to 22 | 4117 to 4118 | `call.asked`, `call.reply` | a tool call that arrived here, and its answer |
| 23 | 4119 | `declare.row` | which tools this part offers |
| 24 to 29 | 4120 to 4125 | `outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `outcall.request`, `outcall.answered` | a call to an outside service: the message to a phone |
| 30 | 4126 | `io.blob_stored` | a stored blob; everybody who uses `outcall` must take it |

What each event holds stands in the README of its library: `lib/mod/NAME/catalog`.

- **Listed, not copied.** The catalog points at the entry of the library. `foryou_entries_test` compares each one.
- All of `notice` is listed. Of `call` the sixteen `call.request_N` are left out: they belong to the system that sends them. Of `outcall` the pairs
  with blobs and headers are left out, and of `io` the parts of a blob: nothing here needs them yet. What is needed later comes at the end.
- Later libraries come at the end too: `watch` (#1677) and those of other applications (#1760).
- The subsystem is `foryou`, not `notice`: a subsystem may not have the name of a library that it lists (`lib/rt/evwire`, finding 3).
- `foryou.lock` is what this prints: `python3 -I -B tools/evlock.py --root . write systems/notices/foryou/catalog`.
