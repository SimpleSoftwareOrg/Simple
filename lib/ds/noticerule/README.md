# lib/ds/noticerule

Whether a notice may interrupt a person, what silence means, and whose answer counts. Pure, whole numbers only, no state, no
clock, no text. Senders only state facts; the table of the application says what each kind may do.

A `noticerule_row` stands for one kind: `first` (who gets it first), `action` (which action it needs, or none), `may_claim`
(set of facts), `answer` (the sign-in an answer needs: `NOTICERULE_WAY_OWN` or `NOTICERULE_WAY_TOUCH`) and `at_once_by_day`.
`first` and `at_once_by_day` are only carried here; the ladder and the sending use them.

## R3, how loud: `noticerule_level`

| Answer | When |
|---|---|
| now | at least one known fact is given **and** `may_claim` has the same fact |
| for you | else, when the row names an action or the entry has choices |
| news | else |

- Facts are bits: 1 something that cannot be undone waits for a person, 2 real users are hurt, 4 everything stands still.
  Other bits make no sound, also when the row has them.
- An entry with choices waits for an answer, so it is never news, even when its row says "none".
- An action nobody filled in (0) or an unknown one counts as needed.

## R6, silence: `noticerule_silence`

`until` and `now` are seconds of the same clock. `until` 0 means no end, `proposal` 0 means none, and choices count from 1.

| Answer | When |
|---|---|
| refused | there is a proposal, and it cannot be undone, or has no end, or is not one of the choices. The time does not matter |
| wait | the end is later than `now`: ask again at `until` |
| take | `now` has reached the end, and there is a proposal: take it |
| stay | the end is reached without a proposal, or there is no end: nothing happens, the entry stays |

**Cannot be undone** means `can_undo` is false **or** fact 1 is given, whether or not the row allows this fact to sound. So a
sender that contradicts itself (fact 1 together with `can_undo`) counts as cannot be undone: with a proposal the request is
refused, without one the entry waits for a person.

## R7, whose answer: `noticerule_counts`

| Way of the answer | Row asks for own sign-in | Row asks for the touch |
|---|---|---|
| own sign-in | counts at each step | no |
| own sign-in with a new touch of the passkey | counts at each step | counts at each step |
| the lead agent | only at the step of the lead, and only when it can be undone | no |
| silence | no: only `noticerule_silence` decides that | no |

- Unknown steps and ways count for nothing. In a row that asks for anything else than the two own ways no answer counts.
- Whether this person is the one the entry is for, the caller checks.

The numbers are for permanent events and never change: facts, levels (1 now, 2 for you, 3 news), steps (1 agent, 2 lead,
3 owners, 4 one named person) and ways (1 own, 2 touch, 3 lead, 4 silence). 0 is never a valid step or way.

## Tests

| Rule | Carried by, in `noticerule_test` |
|---|---|
| R3 | `a_fact_the_kind_may_not_claim_makes_no_sound` |
| R6 | `silence_never_decides_what_cannot_be_undone`, `the_wait_ends_at_exactly_its_second` |
| R7 | `an_agent_never_answers_for_a_person`, a table of every step with every way |

`noticerule_fuzz` takes any bytes: each answer is a known one and the same as in a second computation.
