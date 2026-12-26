# people_book

`members.book` is the pure module that knows who belongs here, who is an owner, who is invited and who is in the team of a project. The
events and the types of the lists are those of `../catalog`; the rules for whoever writes an event are in `../catalog/members_rules.h`. The
folder is not called `members`: names in C begin with the folder's name, and those that begin with `mem` belong to the C library.

| Part | Content |
|---|---|
| descriptor | `people_book_module`; state `people_book_state` (114,240 bytes), scratch 24,336 |
| `members.members`, `members.teams`, `members.invites`, `members.owners` | the four lists of the catalog |
| `members.agreed` | the acts for a new owner or a team that were agreed and wait for the clock, at most 64 |
| `members.run` | the number of this start, whether its `owners_set` has come, who was told already, the second for which the clock is asked |
| slots | the ten of the catalog in their order, `acts.accepted`, `acts.ended`, `caller.ask_sealed`, `caller.known_sealed`, `caller.refused_sealed`, `caller.gone`, `clock.tick`, `clock.wake` |

## What it says

| On | It writes |
|---|---|
| `members.owners_set` | `caller.known_sealed` for the first 64 people; the others at the next ticks, 64 each |
| `members.person_added` | `invite_ended` (*used*) and the news of this person; `person_removed` when nobody invited them and no list names them |
| `members.owner_accepted` | the news; `person_removed` when the right was not there |
| `members.person_removed` | `team_left` for each team, `invite_ended` for each invitation they made and for one to their own address, `caller.gone` |
| `members.team_joined` | `team_left` when no owner agreed to exactly this person and project |
| `members.invite_made` | `invite_ended` for an older one to the same address and for those that are over; for the new one when no owner made it |
| `members.person_sealed` | the news of this person |
| `members.invite_sealed` | `invite_ended` (*withdrawn*, by hand) when who changed the address or the name is no owner |
| `acts.accepted` | `acts.ended` (*failed*) at once, when who agreed is no owner |
| `clock.tick` | `owner_accepted` or `team_joined`, and `acts.ended`, for one act; `invite_ended` (*late*) |
| `caller.ask_sealed` | `caller.known_sealed` or `caller.refused_sealed` |

## Rules

- **The list of `owners_set` gives no right.** It only takes one away: from a row that has the list's key number and is not on it. An owner
  is on the list **and** was accepted: the first by a code, while nobody is an owner, each other by an act that an owner agreed to.
- An act counts at a later `clock.tick`, never after its end, only after the `owners_set` of this start, and only while who agreed is still
  an owner. Person, kind, project and digest are compared with what the lists say then, not with what the event says.
- **A selector sees only its own list**, so some events cannot be judged by one list alone. The handler judges them with all four and
  takes back in the same step what had no right: `person_removed` with the person as `by_person` and *taken out*. Only this may take the
  right from an only owner. The module knows it by its cause and its stamp: all events of one step have the same stamp, and the row keeps
  a mark of the event that made the person or the owner (`made_by`, the lower 40 bits of its number XOR its stamp). A driver's event has
  no cause, so it is a removal like all others.
- **No route may bring `person_removed` into this module.** The `cause` of an event from another system is its number there. The number of
  the acceptance with another stamp (in the lower 40 bits) does not fit. One case is left that the module cannot tell from its own taking
  back: number and stamp together give the mark. So it is when both systems have no clock, because all stamps are then the same, and the
  number is that of the acceptance; with other numbers it needs a stamp that fits by chance.
- **The last owner stays**, whoever removes them, also by the own hand; the case above is the only exception. That an owner stays who
  *can sign in* must be asked before (`people_may_remove`): `passkeys` hears of each removal too, also of one that is refused here, and
  ends the passkeys and the sessions.
- An empty list, or one with other addresses, leaves nobody as owner. Then a code makes the first one again.
- An invitation is for one address and works once. It ends after 7 days at the latest, at exactly that time, and does not count while the
  time is unknown. At most 32 are open; one that is over takes no place. The next to the same address ends the older one. It stays good when
  the inviter is no owner any more but still here.
- 128 people. The next one is refused, nobody is pushed out, and the invitation stays open. A number is never given twice.
- **Addresses are compared only with the same key number.** A digest of zeros is nobody. No address is there twice for the same number.
- `person_sealed` and `invite_sealed` change nothing for somebody who is gone and never who is an owner. A new address needs `why` 3 and
  *by*: for a person the person or an owner, for an invitation an owner. An invitation that somebody else changed ends in the same step, so
  nobody comes in by it. **That a digest with a new key is the same address cannot be checked**, nor that a sealed name stayed the same:
  the driver with the keys answers for it.
- An owner is in every team without a row. An agent, a machine or a token program is in none (`people_asker_in_team`).
- News begin after the `owners_set` of this start, once for each person. Their `conn` is the number of the start in the upper half. An
  address is never sent, a name only when it is sealed.
- A refusal gives the first reason that fits: 1 a bad question, 4 on the list while nobody is an owner, 5 invited, 6 some row or the list has
  another key number, 3 not here.

## Tests

`people_book_owners_test`, `_invites_test`, `_teams_test`, `_people_test` and `_news_test` have the rules above. `people_book_rekey_test` stops a change of
the digest key after each event, starts again and goes on. `people_book_restart_test` starts again after each event of a short story.
`people_book_wake_test` holds the clock to the rules of `lib/rt/evtest`. `people_book_fuzz` mixes the events and checks after each: every new
owner is on the list and came by a code or an agreed act, every new person by an invitation or as the first, every changed invitation by an
owner or a new key, every new team by an agreed act, the last owner stays, no list is over its limits, no address is there twice; and now
and then that a refold gives the same lists.
