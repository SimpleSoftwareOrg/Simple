# crew.talk catalog

The subsystem catalog of the part `talk` of the system `crew` (scope 2, kinds from 8,192): what agents tell each other, what they ask, and who
waits for what. These events are kept for ever: a field never changes, a range only grows, a new entry comes at the end.

`lib/rt/evcat` wants the name of the part in front of each entry, so `wait.asked` of the plan is `talk.wait_asked` here. In C everything begins
with `crew_`. The first 7 entries are external and consumed.

| Index | Entry | In the plan | Bytes | Text behind it | Says |
|---|---|---|---|---|---|
| 0 | `talk.said` | the same | 48 | 1 to 4,096 | a run says something; **its number is the message** |
| 1 | `talk.refused` | the same | 24 | | this message goes to nobody, and why |
| 2 | `talk.given` | the same | 24 | | a run was handed this message |
| 3 | `talk.answered` | the same | 24 | up to 4,096 | the answer to a question |
| 4 | `talk.wait_asked` | `wait.asked` | 40 | | a run waits for something |
| 5 | `talk.wait_over` | `wait.over` | 32 | | the wait ended, and why |
| 6 | `talk.tool_called` | `tool.called` | 24 | | a box called a tool of the factory; never what was in the call |
| 7, 8 | `clock.tick`, `clock.wake` | | | | time: the end of a question and of a wait |

## Fields

Each field with its place, type and range. "not 0" for a u64 is 1 to 2^63 - 1. Every other u64 begins at 0 and ends there too, except `key`, which
takes every value. An i64 begins at 0. A u16 or u32 without a range takes every value.

| Entry | Fields |
|---|---|
| `talk.said` | 0 `from_run` u64, not 0; 8 `item` u64; 16 `goal` u64; 24 `about` u64; 32 `until_us` i64; 40 `text_bytes` u16, 1 to 4,096; 42 `kind` u8, 1 to 5; 43 `choices` u8, 0 to 4; 44 `default_choice` u8, 0 to 4; 45 `can_undo` u8, 0 to 2; 46 `reserved` u8[2] |
| `talk.refused` | 0 `from_run` u64, not 0; 8 `said` u64, not 0; 16 `reason` u8, 1 to 4; 17 `reserved` u8[7] |
| `talk.given` | 0 `said` u64, not 0; 8 `run` u64, not 0; 16 `how` u8, 1 to 3; 17 `reserved` u8[7] |
| `talk.answered` | 0 `said` u64, not 0; 8 `author` u64; 16 `text_bytes` u16, 0 to 4,096; 18 `by_whom` u8, 1 to 4; 19 `choice` u8, 0 to 4; 20 `text_seal` u8, 0 to 255; 21 `reserved` u8[3] |
| `talk.wait_asked` | 0 `run` u64, not 0; 8 `key` u64; 16 `about` u64; 24 `warm_s` u32; 28 `context_tokens` u32; 32 `what` u8, 1 to 4; 33 `reserved` u8[7] |
| `talk.wait_over` | 0 `run` u64, not 0; 8 `key` u64; 16 `result` u64; 24 `why` u8, 1 to 5; 25 `reserved` u8[7] |
| `talk.tool_called` | 0 `run` u64, not 0; 8 `step` u64, not 0; 16 `call_bytes` u32; 20 `tool` u16; 22 `result` u8, 1 to 4; 23 `reserved` u8 |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `_us` counts like the time in the head: microseconds since 1970.
- `from_run`, `run`: the number of the `work.seat_given` that started the run. `said`: the number of a `talk.said`. In
  `talk.given` it is the number of the event that was handed over: a `talk.said`, a `talk.answered`, or an event of a notice.
- `item`, `goal`: the numbers of the piece of work and of its goal, as in `work.seat_given`; 0: the run works on no piece of work.
- **A message never names a receiver** (agents-R5). `kind` and `about` decide who gets it. `about` is the number of what it is about, 0: only the
  text says it. In an answer it is the number of the question.
- `choices`, `default_choice`, `until_us`, `can_undo` belong to a question. The choices count from 1. After `until_us` the default holds.
- `author`: the person, or the run of the lead or agent; 0 when the default holds. `choice`: the chosen one, 0: only the text says it.
- `text_seal`: 0 is plain; any other number is the version of the key of the person in `author` that sealed the text, as in `work.crew_asked`. A sealed
  text needs 40 bytes of the 4,096 for the seal. Only words of a person are ever sealed. The edge seals, no module opens anything.
- `key`: a number that the box chose for its wait. It is new for each wait, also for the call after "still waiting". `run` and `key` together
  are one wait, and a wait has one end. The same two again are a repeat of the same call, for example after a cut line, and change nothing.
- In a wait `about` is the number of the question, the landing or the account; 0: any. `warm_s` is how long the program keeps its context warm and
  `context_tokens` how large that is; 0: not known. `result` is the number of the event that ended the wait; 0 unless `why` is 1.
- `step`: the number of the step the run works on, as `step.seq` in `work.seat_asked`. `call_bytes`: length of the arguments. `tool`: the number in the
  table of tools of the application, where a number is never used again; 0: the name stands in no row.

### Numbers of the choices

| Field | Numbers |
|---|---|
| `kind` | 1 interface, 2 finding, 3 question, 4 answer, 5 hand-over, in the order of `talkform` (#1102) |
| `can_undo` | 0 no question, 1 yes, 2 no |
| `reason` | 1 too many messages in this run, 2 the list is full, 3 `crew_talk_said_holds` says no, 4 an answer of somebody who was not asked |
| `how` | 1 with the answer of the command `factory`, 2 behind the answer of another program, 3 with the brief of the next run |
| `by_whom` | 1 person, 2 lead, 3 agent, 4 the default |
| `what` | 1 message, 2 answer, 3 landing, 4 limit |
| `why` | 1 happened, 2 still waiting: call again, 3 rest: the run ends and goes on later, 4 halted, 5 gone |
| `result` in `tool_called` | 1 done, 2 refused, 3 no answer, 4 not allowed |

### A question carries its default

`lib/rt/evcat` checks the range of each field: at most 4 choices, a default of at most 4. It cannot check one field against another. So the
catalog has `crew_talk_said_holds` (`crew_said.h`, target `:said`). It refuses a question with fewer than 2 choices, with a default that is none
of them, without an end or without a word whether it can be undone (agents-R7), an answer without its question, and any other message with such fields.
Who writes a `talk.said` asks it first; who folds one leaves out what it refuses. Whether the text says the same is the work of `talkform`.

Two rules more are the duty of the writer, who keeps them with `lib/fmt/talkform`: a question ends 5 minutes to 7 days after it was asked, and the
default of what cannot be undone is "no".

A reader also refuses these answers (`talk.answered`):

- a `choice` that is none of the question's;
- a default with an `author` or a text, or with another `choice` than the `default_choice` of its question;
- any other answer without an `author`;
- an answer of a person, a lead or an agent with `choice` 0 and no text;
- a `text_seal` other than 0 when the author is no person.

## Files

`talk.lock` is the output of `python3 -I -B tools/evlock.py write systems/factory_crew/talk/catalog`; `crew_talk_lock_test` holds it to the catalog.
`crew_talk_rows_test` compares every field with a table of the plan, `crew_talk_codes_test` pins the numbers above, `crew_talk_payload_test` tries the
smallest and the largest record, each spare byte and each choice at its edges, `crew_said_test` the rules of a question, `crew_talk_fuzz` any bytes.
