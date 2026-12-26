# lib/ds/landdoor

The one place that says whether anything may land now, and why not. The state is a fold over facts: the same facts give
the same bytes again. Pure, no clock. The caller owns the state (about 5 KB); all zero is a door nobody has told anything,
and it is shut.

`landdoor_apply` enters one fact. A fact that does not fit the state changes no byte and gets a named refusal.
`landdoor_look` gives `open`, `only repairs` or `shut`, and every reason that holds with the time it began.

| Reason | Door | Opened by |
|---|---|---|
| other writer: another program writes the branch | shut | the machine, when this program is the writer |
| old number: this program has an old writer number | shut | the machine |
| one copy: the last landing is not on a second machine | shut | the machine, when a second copy exists |
| wrong tree: a landed tree was not the proven one | shut | a person |
| answer withdrawn: something landed on an answer that no longer counts | shut | the machine, for each question once it was built again, fresh, and is green; or a person, for all at once |
| stopped: a person stopped it | shut | a person |
| good behind: the line `good` is too far behind | only repairs | the machine |

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| started | time | "other writer" and "one copy" are not told again, unless they hold already | changes nothing |
| began | reason, time; question when an answer was withdrawn | the reason holds from this time | holds already |
| gone | reason; question, fresh, green for a withdrawn answer | the cause is gone, the reason ends | only a person, does not hold, no such answer, not fresh, not green |
| person opened | reason | the reason ends | not for a person, does not hold |

- **Not told.** After a start nobody has said yet who writes and where the copies are. Then both reasons shut the door with
  the word `not told`, so that a screen does not claim another writer. Their time is the one of the start.
- **Several reasons** hold at once, and each needs its own opening.
- **Time.** A reason told again keeps its first time. For withdrawn answers it is the time since which at least one is
  open; each question has its own time in `answers`.
- **A person** cannot open what is a matter of fact: another writer, an old number, a missing copy, `good` behind. A
  withdrawn answer a person can open: a question that stays red would keep out its own repair for ever.
- **128 withdrawn answers** are kept by name. One more is not forgotten: it sets `unnamed`, and then only a person can end
  this reason.

Who finds out a fact, who may press the button and what a repair is: not here. A shut door stops landings only; offers,
reviews and builds do not ask it.

`tests/landdoor_test.c` covers the reasons and the start, `tests/landdoor_answers_test.c` withdrawn answers,
`tests/landdoor_refusal_test.c` every refusal, and `tests/landdoor_fuzz.c` random facts: for each of the seven reasons the
door is never further open than the history of its facts allows, a fact told twice or refused changes no byte, and the same
facts give the same state.
