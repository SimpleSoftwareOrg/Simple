# run.issues

A module of the `run` subsystem of the `factory` system (#302). It keeps the list of open issues the screen and the
tools offer, selector `run.issues` (8,224 bytes): when it was read, how many rows, the rows as `run/listing` writes them
(`<number>\t<title>\n`, at most 40), whether a reading is at work, and why the last one failed.

| Handles | Emits | When |
|---|---|---|
| `rt.started` | `run.issues.wanted {ask_seq = its seq}` | the list is empty and no reading is at work |
| `run.issues.wanted` | `run.wanted` for the program `gh-issues`, no arguments, in directory `gh` | no reading is at work |
| `proc.output_stored` | `run.issues.listed` | the first stdout chunk of the reading; only this event lets a handler open it |
| `proc.exited` | `run.issues.listed` with no rows | code 0 and no output |
| `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused`, `run.refused`, `run.lost` | `run.issues.failed` with the reason | the reading did not end with code 0 |

The step's id is made from the seq of `run.issues.wanted` (`run/steps`, field 41), so two readings never share one and
`run.keep` refuses none. An answer of an older reading is ignored. A failure keeps the rows that were there. The titles
come from outside: they are shown, and one may become a pull request's title; nothing in them is followed.
