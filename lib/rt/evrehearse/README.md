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
4. The stored records, never the made ones, are folded into the states. The one exception is the list `kinds`.

## What the caller gives

- `application`: the wiring of the new version.
- `systems`: one opened, unused `evdry` for each system, in the order of the application, each opened in its place of
  this application (`evdry_config.application`).
- `rows`: `evrehearse_row_count` rows; `memory`: `evrehearse_memory_bytes(group_bytes)` bytes on an 8 byte border.
- `judge` (may be missing): is called for each difference with the stored and the made records of the step. The bytes
  hold only during the call. "true" means that the difference is wanted. Without a judge every difference is wrong.
- `now_ns` (may be missing): a clock for the time of a try.
- `kinds` (may be missing): the kinds of a conversation in which the new version is answered by itself, see
  below.
- `old_version`: when it is not 0, only steps of this version are judged. The others are folded and counted.

Run `evreplay` with `fold_only` first: it checks the links between the systems and the names in the file. This package
does not.

## A conversation that depends on the version

Some state is the answer to what the code itself says of itself: a program sends the texts of its tools, a second system
accepts them, and until then every call is answered with "not ready". With a changed text the past holds only the yes to
the old text, so every later call would be answered "not ready": all of them wrong, none of them judged.

`kinds` lists the records of such a conversation, by system and kind:

- `EVREHEARSE_FRESH`: a stored record of this kind keeps its number and is not folded (`evdry_skip`). In its place the
  made records of these kinds are folded (`evdry_add`). They go along the routes into the other systems, the new code of
  those answers, and so on until nobody has more to say. Only records of fresh kinds go this way. An own input of a fresh
  kind is an ordinary input.
- `EVREHEARSE_ASKS`: as `EVREHEARSE_FRESH`, and its system waits until the other system has received it and the last fresh
  record which that made as an answer has come back. A fresh record that answers nobody ends no wait.
- `EVREHEARSE_BESIDE`: a record that comes along with a fresh one, such as a timer. It is folded from the file. It may
  differ in a step in which fresh records differ as well, and in a step that came in while the stored `EVREHEARSE_ASKS`
  records of its system still waited: here the answer is there at once, so the timer for asking again is not set.

When a step differs and its fresh records differ, the rest of the step is compared without the listed records: number,
kind, content and time must be the same, and each cause must be a record of the same kind with as many records of its use
(listed as fresh, listed as beside, not listed) before it. Only the numbers (`seq`) may have moved. When that holds, `why` is
`EVREHEARSE_ONLY_FRESH`, or `EVREHEARSE_ONLY_BESIDE` when the fresh records are the same; else it is the difference in the
rest, and that one cannot hide.

**The judge must look at the records beside.** `place.beside` is 1 when they differ too: a timer that is missing or set to
another time is not found by anybody else.

**A run in which `dropped` or `unjudged` is above 0 is not proven.** What a received fresh record sets off, besides further
fresh records, is compared with nothing: `dropped` counts such records of the new code, `unjudged` those in the file.

`talk` in `evrehearse_step` holds the conversation of the step: the made fresh records, the received ones and the answers,
in their order. The judge must look at it: whether the answer was a yes is not known here. The whole conversation
of a step must fit into `group_bytes`. One that has no end, or an answer that is refused, is counted in
`unanswered`; when the step differs it is `EVREHEARSE_NO_ANSWER`.

Every route out of a fresh kind must lead into a fresh kind, else the run is refused with `EVREHEARSE_ARG`; so
is a list together with `old_version`. Leave a kind
out when its content does not follow from the code alone: a fresh record is never compared with an answer from outside.

## What comes back

| `why` | the first thing that differs in a step |
|---|---|
| `EVREHEARSE_BYTES` | record `record` of the step differs at byte `byte` |
| `EVREHEARSE_FEWER`, `EVREHEARSE_MORE` | all records before `record` are the same, then one is missing or one is new |
| `EVREHEARSE_REFUSES`, `EVREHEARSE_TAKES` | the new code refuses a step that was taken, or takes one that was refused |
| `EVREHEARSE_NO_INPUT` | the new code does not take the input: not an input kind any more, a value outside its limits, or a step with too little room. |
| `EVREHEARSE_ONLY_FRESH` | records of fresh kinds differ, maybe records beside too (`place.beside`), nothing else. The first fresh one is named |
| `EVREHEARSE_ONLY_BESIDE` | while the past waited for its answer: records beside differ, or (`place.beside` is 0) a listed record stands at another place among the others |
| `EVREHEARSE_NO_ANSWER` | the step differs, and its conversation did not end. Wrong at once, the judge is not asked |

- `record` counts the stored records of the step from 0 (its input), `made_record` the made ones. They are the same number
  unless records of the listed kinds stand before them.
- `last_wrong` and `after_wrong`: where the last wrong step stands, and how many judged steps came after it. A file that
  several versions wrote differs in its old part, also with unchanged code; what the running version wrote stands at the
  end, and there every step should be the same. Give each group of old differences a name and the change it comes from;
  one that has no name, or stands later than its group, is not known.
- `counts`: `steps` = `same` + `wanted` + `wrong`. `refused` counts the judged steps that the new code refuses.
  `fresh` counts received records of fresh kinds: neither folded nor judged. `other_version` and `unrouted` (the new wiring has no route into this kind) are folded and not judged.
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
