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

## The projects after the first

`run.list.asked` says that a tool wants a fresh list; `run.project.issues` is the one answer, written when the program has ended: *read* (the rows, as `run/listing`
writes them) or *failed* (with the reason; the known rows stay). For a question the module starts the program `gh-issues-pN` in the folder `gh`, with the step id made from
the seq of the question.

| Handles | Emits | When |
|---|---|---|
| `run.list.asked` | `run.wanted` | the project has a place, and its list is not being read |
| `proc.exited` | `run.project.issues`, read, no rows | code 0 and no output |
| `proc.exited` | `run.list.check` with the hash of the output | code 0 and the output came whole, in one piece |
| `run.list.check` | `run.project.issues`, read with its rows; failed (`bad content`) when no row can be read; failed (`lost from the store`) when it cannot be opened | only this event lets a handler open the output |
| `proc.exited` with another code or an output in pieces, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused`, `run.refused`, `run.lost` | `run.project.issues`, failed | the reading is still open |

Unlike the list of the first project, output that no row can be read of is never an empty list, and output before a bad end is never a list.

The fold ends a question at the end of its step, not at the answer. So a list whose reading was at work when an older program started once comes free by
itself: that program writes `run.lost` for the step and no answer, and the next call asks again. The rows known before stay, and a list that was never read is still
"not read yet", never an empty one. While a list is being read, another question for it does nothing. The table has 4 places: a fifth project takes the place of the one
that was asked for the longest ago; when all four are being read, the question is dropped and can be asked again. Selector `run.lists`, 33,120 bytes
(`run_book_lists.h` of `run_book`).

## Steps

The step's id is made from the seq of `run.issues.wanted` (`run/steps`, field 41), so two readings never share one and
`run.keep` refuses none. An answer of an older reading is ignored. A failure keeps the rows that were there. The titles
come from outside: they are shown, and one may become a pull request's title; nothing in them is followed.
