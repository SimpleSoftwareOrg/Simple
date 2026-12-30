# apps/factory/check

`factory-check replay DIR [LEAST-STEPS]` runs the whole past of a factory through this version of the program and says whether each step gives the
same bytes again. It is the first question before a new version takes over a folder.

`DIR` is a folder with `events.raw` and `blobs`, best a copy. No event is changed, nothing is sent and nothing is started: the program has the
modules of the factory, its events and its memory, but no driver. It makes nothing in the folder either: without `blobs` the answer is "not proven".

| Exit | Word | Meaning |
|---|---|---|
| 0 | same | every step gave the same bytes, and there were at least `LEAST-STEPS` (1000) of them |
| 1 | different | a step, a kind, a system or a route is another one in this version |
| 2 | not proven | the file is missing, damaged, cut off at its end, imported or too short, a blob is missing, or it has steps of routes that are gone |
| 3 | | wrong words |

- For a difference it says where it stopped. If a recorded event stands there, it names it: system, number, place in the file and kind. If a
  step gives other bytes, it adds the first field that differs, or says that this version writes a record of another length, one more or none.
  If the kinds or the systems differ, or the last step of the file is not whole, no event stands there.
- For a file with kinds that this version does not know it names the first event of such a kind, by the number of the kind.
- For "same" it lists the handlers whose kind never came in this file. The replay says nothing about them.
- It prints names and numbers, never the content of an event or of a file.
- A blob is read whole and compared with its name. One that is missing or damaged is given to the step as missing, and then the
  answer is never "same".

A file that several versions wrote is usually "different": each step is compared with what the version of that day wrote, and the first wanted
change ends the comparison. The answer then says only where that is, not that the new version is bad. Comparing each step for itself, with the
wanted changes named, is the work of `lib/rt/evdry` and what comes after it.

"Same" says nothing about the way back. That is judged by `apps/factory/handback`, with the program of the old version.

Limits: 2048 kinds, 256 named handlers, blobs of 1 MiB.
