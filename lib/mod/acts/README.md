# acts

`acts.book` is the pure module that keeps what waits for a person's touch. An act that cannot be undone happens only after a person has
agreed to exactly this act, and silence is no. It never does the act itself. The events and the type of the list are those of `catalog`; the
rules for whoever writes or hears an event are in `catalog/acts_rules.h`.

| Part | Content |
|---|---|
| descriptor | `acts_module`; state `acts_state` (144,912 bytes), scratch one list (144,904) |
| `acts.waiting` | the open acts, from `acts.asked`, `acts.accepted`, `acts.ended` |
| `acts.clock` | the second for which the clock is asked, from `clock.tick`, `clock.wake`, `rt.started` |
| slots | the five of the catalog in their order, `clock.tick`, `clock.wake` |
| reads of others | `members.members` (`people_members`), `members.teams` (`people_teams`), `passkeys.keys` (`passkeys_keys`), as they stand when the yes arrives |

## What it says

| On | It writes |
|---|---|
| `acts.asked` | `ended` (*late*) for each act that is over, when a new one opens; nothing more when it is open now, or was already; `ended` (*refused*) for the 17th of one asker, the 65th of all, and without a known time; `ended` (*late*) when its end is over |
| `acts.agreed` | always exactly one: `accepted` when the yes counts, `not_counted` with the reason when it does not |
| `clock.tick` | `ended` (*late*) for each act that is over |

Everything it ends has `by_person` 0. It asks for the clock at the first end, at least once an hour while an act is open.

## Rules

- **Silence is no.** An act ends at `until_us`, at exactly that time, and 7 days after the question at the latest. Who has no end to say
  writes `INT64_MAX`.
  A question into a team (kind 11) always waits its 7 days, whatever end it names, so that nobody ends the same question of somebody else.
- **An asker acts on `acts.accepted` and on nothing else**, and only when `acts_may_use` answers `ACTS_USE_NOW` (`catalog/README.md`, "What an asker
  does"). This module writes it when a yes counts, and it holds all that an asker needs. `acts.agreed`
  is the note of the driver that a person touched: it opens nothing, and no other module and no other system may hear it. `acts_wiring_good` holds
  an application to that.
- **A yes that does not count changes nothing.** The act stays open for the person who may agree, and `not_counted` says why. An act that is over
  ends with the next `clock.tick`.
- **A yes** is good until the `until_us` of its `accepted`, 10 minutes after it, once, and only for its own act; also when the act itself would have
  ended before. A second yes changes nothing. An end that comes after them changes nothing either: who needs longer for the act
  answers `done` as soon as it cannot be taken back.
- `agreed` and its answer are one step, which is stored whole or not at all. Should a list hold an `agreed` without an answer, the act is still
  open and the person touches again.
- **An act that is over takes no place**, also before the clock has come: the same question is then a new act, and it does not count for the 16 and the 64.
  Its `ended` (*late*) then stands behind the new `asked`. An asker in another system never learns the number of its act and could not tell the two
  apart. So **each new question gets a new reference, never one used before**, and an `ended` with a reference the asker no longer waits for is ignored.
- **Who may agree** (`acts_may_agree`): an owner with two passkeys, for every kind but one. *New passkey*: the person in `whose` and nobody
  else, also an owner with one. *Money limit*: also the person in `whose`. *New version*: also each person of the team of the project in
  `whose`. An owner with one passkey agrees to nothing but a new passkey. The yes names a passkey of this person: an agent has none.
- A yes that counted stays good when the person is removed afterwards.
- `agreed`, `accepted` and `ended` count only with the reference and the asking part of the act.
- The same kind, digest, asking part and reference is the same act while it is open; its first text and end stay.
- *One asker* is the number and the class together, so the agent of a person does not fill the place of the person.
- `acts_listed` leaves out the acts behind a question to a person (asking part 1). The class of the asker is in each row, so that a page can
  say that an agent asks.

The challenge of the passkey contains number, kind, digest and text; the edge checks it before it writes `agreed`. This module does not
check the proof again.

## Tests

`acts_yes_test`, `acts_rights_test` and `acts_asked_test` have one test for each rule above, `acts_wake_test` holds the clock to the rules of
`lib/rt/evtest`. `tests/acts_asker.c` is the example of an asker: a new reference for each question, deaf to the end of an earlier one, and it acts only by
`acts_may_use`; `acts_asker_test` tries it with a late end, a yes that arrives a day late, a yes for another project
and a tick from before the yes. `acts_restart_test` stops a small story after each event and after each act that was done. The people in them come from a small
stand-in for `members` (`tests/acts_people.c`), the passkeys from the real module. `acts_fuzz` mixes all events and checks after each step: no
list over its limits, no question twice, one answer to each yes, no change by a yes that does not count, no yes of somebody who may not,
nothing open after its end, and the same list after a refold.
