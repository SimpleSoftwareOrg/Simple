# evrehearse: the whole past against new code, step by step

`evreplay` answers "same" or "different" and stops at the first difference. `evrehearse_run` goes through a whole event
file and asks the new code about every step on its own. It counts what is the same, what differs as wanted and what is
wrong, per system and input kind. It writes nothing and keeps nothing.

## How a step is judged

A step is an input (an event without a cause, or a received record) and the records with a cause behind it, of the same
system in the same group. For each step:

1. The new code tries the input in an `evdry` of its system. The states of that `evdry` stand where the stored records
   put them, so a difference in one step does not make the later ones look wrong.
2. The made records get the version of the stored input in their heads: who wrote a record is no difference.
3. They are compared with the stored records byte for byte, without the check sums.
4. The stored records, never the made ones, are folded into the states.

## What the caller gives

- `application`: the wiring of the new version.
- `systems`: one opened, unused `evdry` for each system, in the order of the application, each opened in its place of
  this application (`evdry_config.application`).
- `rows`: `evrehearse_row_count` rows; `memory`: `evrehearse_memory_bytes(group_bytes)` bytes on an 8 byte border.
- `judge` (may be missing): is called for each difference with the stored and the made records of the step. The bytes
  hold only during the call. "true" means that the difference is wanted. Without a judge every difference is wrong.
- `now_ns` (may be missing): a clock for the time of a try.
- `old_version`: when it is not 0, only steps of this version are judged. The others are folded and counted.

Run `evreplay` with `fold_only` first: it checks the links between the systems and the names in the file. This package
does not.

## What comes back

| `why` | the first thing that differs in a step |
|---|---|
| `EVREHEARSE_BYTES` | record `record` of the step differs at byte `byte` |
| `EVREHEARSE_FEWER`, `EVREHEARSE_MORE` | all records before `record` are the same, then one is missing or one is new |
| `EVREHEARSE_REFUSES`, `EVREHEARSE_TAKES` | the new code refuses a step that was taken, or takes one that was refused |
| `EVREHEARSE_NO_INPUT` | the new code does not take the input: not an input kind any more, a value outside its limits, or a step with too little room. |

- `last_wrong` and `after_wrong`: where the last wrong step stands, and how many judged steps came after it. A file that several versions wrote
  differs in its old part; what the running version wrote stands at the end, and there every step should be the same.
- `counts`: `steps` = `same` + `wanted` + `wrong`. `refused` counts the judged steps that the new code refuses.
  `other_version` and `unrouted` (the new wiring has no route into this kind) are folded and not judged.
- An own input is checked against its limits, as on the day it came in. A received record is not, as in the running host.
- `evrehearse_row_of`: the counts of one input kind, and how many records of a kind were `stored` and `made`.
- `evrehearse_never`: kinds that were neither stored nor made (`module` is NULL), and handlers (`module` is its name)
  whose kind never came up in a try. Nothing is proven about these. A step that is refused half way counts its kind as
  tried.
- `evrehearse_time_ns(row, 990)`: the upper border of the power of two below which 990 of 1000 tries stayed.
- Report and rows hold counts, numbers and places, no values. Only the judge sees bytes, and `memory` still holds the last
  records when the run has ended.
- Open the systems with `check_states`: else a step that writes into a state of somebody else is not noticed.

A result other than `EVREHEARSE_DONE` means that the walk stopped: the counts of the whole steps before it stand, the rest
of the file is not judged. `stopped_at` names the record; it is empty when the file itself could not be read on
(`EVREHEARSE_CORRUPT`, `EVREHEARSE_IO`). A record whose layout does not fit its kind ends with `EVREHEARSE_TAKE`.
`EVREHEARSE_KIND` is a stored kind that the new code does not have at all,
`EVREHEARSE_TAKE` and `EVREHEARSE_TRY` carry the answer of `evdry` in `dry`, `EVREHEARSE_IMPORT` is an import that never ended.

## Not in it

The verdict and the list of wanted differences belong to the caller. Inputs that were put aside (#1442) and several
files at once come later.
