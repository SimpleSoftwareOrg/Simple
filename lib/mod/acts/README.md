# acts

`acts.book` is the pure module that keeps what waits for a person's touch. An act that cannot be undone happens only after a person has
agreed to exactly this act, and silence is no. It never does the act itself. The events and the type of the list are those of `catalog`; the
rules for whoever writes or hears an event are in `catalog/acts_rules.h`.

| Part | Content |
|---|---|
| descriptor | `acts_module`; state `acts_state` (144,912 bytes), scratch one list (144,904) |
| `acts.waiting` | the open acts, from `acts.asked`, `acts.agreed`, `acts.ended` |
| `acts.clock` | the second for which the clock is asked, from `clock.tick`, `clock.wake`, `rt.started` |
| slots | the three of the catalog in their order, `clock.tick`, `clock.wake` |
| reads of others | `members.members` (`people_members`), `members.teams` (`people_teams`), `passkeys.keys` (`passkeys_keys`), as they stand when the yes arrives |

## What it says

| On | It writes |
|---|---|
| `acts.asked` | nothing when the act is open now, or was already; `ended` (*refused*) for the 17th of one asker, the 65th of all, and without a known time; `ended` (*late*) when its end is over |
| `acts.agreed` | nothing when the yes counts, when its act is not open or has its yes, or when it names another question; `ended` (*refused*) when this person may not agree; `ended` (*late*) at the end of the act or after it |
| `clock.tick` | `ended` (*late*) for each act that is over |

Everything it ends has `by_person` 0. It asks for the clock at the first end, at least once an hour while an act is open.

## Rules

- **Silence is no.** An act ends at `until_us`, at exactly that time, and 7 days after the question at the latest. Who has no end to say
  writes `INT64_MAX`.
- **A yes** is good for 10 minutes, once, and only for its own act. These 10 minutes count from the yes, also when the act itself would have
  ended before. A second yes changes nothing. An end that comes after them changes nothing either: who needs longer for the act
  answers `done` as soon as it cannot be taken back.
- **A yes that does not count ends its act in the same step.** Its `ended` stands right behind it, with reference and asking part, and the question
  can be asked again. **So `acts.agreed` alone is no leave to act.** A module of the same system that hears it sees the lists as they were before it,
  and asks `acts_yes_fits` and `acts_yes_allowed`; later `acts_yes_good` on the row says it. Another system cannot see the lists: whoever joins
  it here has to see to it that a refused yes starts nothing there.
- **Who may agree** (`acts_may_agree`): an owner with two passkeys, for every kind but one. *New passkey*: the person in `whose` and nobody
  else, also an owner with one. *Money limit*: also the person in `whose`. *New version*: also each person of the team of the project in
  `whose`. An owner with one passkey agrees to nothing but a new passkey. The yes names a passkey of this person: an agent has none.
- A yes that counted stays good when the person is removed afterwards.
- `agreed` and `ended` count only with the reference and the asking part of the act.
- The same kind, digest, asking part and reference is the same act while it is open; its first text and end stay.
- *One asker* is the number and the class together, so the agent of a person does not fill the place of the person.
- `acts_listed` leaves out the acts behind a question to a person (asking part 1). The class of the asker is in each row, so that a page can
  say that an agent asks.

The challenge of the passkey contains number, kind, digest and text; the edge checks it before it writes `agreed`. This module does not
check the proof again.

## Tests

`acts_yes_test`, `acts_rights_test` and `acts_asked_test` have one test for each rule above, `acts_wake_test` holds the clock to the rules of
`lib/rt/evtest`, and `acts_restart_test` stops a small story after each event and after each act that was done. The people in them come from a small
stand-in for `members` (`tests/acts_people.c`), the passkeys from the real module. `acts_fuzz` mixes all events and checks after each step: no
list over its limits, no question twice, no yes of somebody who may not, nothing open after its end, and the same list after a refold.
