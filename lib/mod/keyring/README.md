# keyring

`keyring.ring` is the pure module that knows which keys exist, which machines and which paper can open the book they lie in, and where a
key stands. **It never sees a value**: no event has a field for one. The events and the types of the lists are those of `catalog`. Files,
screens and the locking itself are the work of others.

| Part | Content |
|---|---|
| descriptor | `keyring_module`; state `keyring_state` (141,792 bytes), scratch 11,944 |
| `keyring.keys` | 32 keys and 32 logins: version, who changed it, last use at each place, copies, stale or not; and the newest book again |
| `keyring.openers` | 32 openers with their public part |
| `keyring.waiting` | 8 questions with the whole public part, until the act has ended |
| `keyring.book` | number, digest, openers and copies of the newest locked book |
| `keyring.agreed` | acts that were agreed and wait for the clock, at most 64 |
| `keyring.run` | the lock that is wanted, which `book_locked` was the last that counted, how often a number was too old, for each opener why it left, the second for which the clock is asked |
| `keyring.choice` | set by the application at the start and never changed: how many copies are wanted, or *alone* |
| slots | the ten of the catalog in their order, `acts.asked`, `acts.ended`, `acts.accepted`, `clock.tick`, `clock.wake` |

## Handler and fold side by side

The handler sees the state before its event. What it writes is folded in the same step, in the order given here.

| On | Handler | Fold |
|---|---|---|
| `key_changed` | nothing | `keys`: refused when the name does not fit, the form is another or the version is not newer (version 0, *not known*, and *missing* always count); otherwise the new version, *here only*. *Stale* goes only with a newer value |
| `key_used` | nothing | `keys`: number added up; time and version of the latest use at this place, in whatever order the reports come |
| `key_stale` | nothing | `keys`: the mark, when we wrote it and the version is still the same |
| `opener_asked` | 1. no more than 8 open questions, the parts fit. 2. may this opener come in. 3. `acts.asked` | `waiting`: 1. questions that got no act go. 2. the same check of place and parts. 3. the question with its public part |
| `opener_added` | nothing | `openers`: the row, when we wrote it, there is room, and neither machine nor public part is there already. `run`: this number has not left any more |
| `opener_removed` | nothing | `openers`: the row goes, when we wrote it and it may leave. `run`: why this number left |
| `book_lock_wanted` | nothing | `run`: number, openers and why, when we wrote it |
| `book_locked` | 1. is its number higher than that of the newest book; when not, nothing. 2. `key_stale` for the keys that can be in it, when a machine that was taken out is still in it. 3. `book_lock_wanted` when its openers are not those of the list | `keys`, `book`: 1. the same check. 2. the new book without copies. 3. every key that stands there is in it. `run`: 1. the same check. 2. its number and place in the log, and the tries begin again |
| `book_not_locked` | `book_lock_wanted` with a higher number, when the reason is *old number* and the number is the wanted one; at most 32 times | `run`: one more try, by the same check |
| `book_copied` | nothing | `keys`, `book`: one more machine, when number and digest are those of the newest book and the machine is not counted yet |
| `acts.asked` | nothing | `waiting`: the question gets the number of its act, when the `acts.asked` came out of this very question |
| `acts.ended` | nothing | `waiting`, `agreed`: the row goes, when act, reference and part are the same |
| `acts.accepted` | asks for the clock, when the act is ours, new and there is room | `agreed`: the row, by the same check |
| `clock.tick` | 1. acts that are over go. 2. one act: `opener_added`, `opener_removed`, `key_stale`, `book_lock_wanted`, `acts.ended`. 3. asks for the clock again | `agreed`: acts that are over go; the one that was done goes by its `acts.ended`. `run`: the clock was here |
| `clock.wake` | nothing | `run`: the second that was asked for |
| `started` | `book_lock_wanted` when the lock is still open; asks for the clock | `run`: no second asked for, the tries begin again |

## Rules

- **Nobody comes in without the touch of a person.** The question goes out as `acts.asked`; its reference is the number of the
  `opener_asked`. The digest is over kind, machine, the opener that is replaced and since when it is there, and the whole public part. The
  text gives the number of the machine and the *short form*: the first ten bytes of the SHA-256 of the public part, in five groups. It must be
  compared with what the new machine shows. When the act is agreed, everything is computed again from the state and compared.
- `acts.accepted` counts, not `acts.agreed`. An act is done at a later `clock.tick`, never after its end, one at each tick.
- **`opener_added`, `opener_removed`, `key_stale` and `book_lock_wanted` without a cause change nothing.** A driver's event has none. No route
  and no other module may bring these four in: from there they would have one.
- A machine that asks for itself is refused, except the very first while there is no opener, and it needs the touch too. It may also ask
  for the first paper. A machine or a public part that is there already is refused.
- **The last machine and the paper stay.** Paper is only replaced: the new one comes in first, the old one leaves in the same step. For that
  one of the 32 places must be free. A second paper beside the first is refused.
- **A machine that was taken out** (*gone* or *stolen*) is out of the next lock at once. A key that was there while the machine was an opener
  is stale until a newer value is set. **Taking the machine out alone does not help: who has an old copy of the book and that machine still
  opens the old copy.** Only new values at the places that gave the keys help.
- **What was first is decided by the log, never by the clock**: a time can be unknown, and a clock can be set back. Only a key that was removed
  or missing before the machine came in is not stale.
- A value is new when it was `set` (1), its version is higher than each one before, also than those from before a lost book, and its
  fingerprint is neither zero, nor the one before, nor the one from the theft. So a value that comes *back*, is *renewed*, *found* or *removed* stays stale, and so does a doubled or late event.
- When a lock still names a machine that was taken out, all keys are stale again, also those set in between, and the lock is wanted anew. Only a
  key that was gone before the last lock is left out: it cannot be in this book.
- A `book_locked` that is told twice, or late with a lower number, changes nothing.
- The number of an opener is given again only when neither the list, the newest book nor the wanted lock names it.
- A lock is wanted only when there is a machine and a paper. Its number is one higher than the last; after *old number* 2, 4, 8 and so on. Other
  reasons are not tried again before the next start.
- **A key is done when it is on another machine.** `keyring_safety_of`: *here only* until `book_copied` came for a book that was locked after
  the key changed, *copied* from then on. `copies_wanted` 0 without `alone` counts as 1. An application on one machine sets `alone`, and
  the state says *alone by choice*.
- `keyring_at_start` compares the version in the book with the state: *found* or *missing at start*, as the key page does it. The page
  writes the event.
- When all 32 places of a form are taken, a new key takes the place of the one that was removed first and is not stale. When there is
  none, it is not recorded.

## What it asks of others

- The driver that locks writes `key_changed` before the `book_locked` that has the key. The other way round the key stays *here only* until
  a book with a higher number is locked.
- Version numbers go on after a lost book. When they begin again at 1, a stale key stays stale until they have passed the old ones.
- Before it locks, the driver compares the openers of `book_lock_wanted` with the list. The module only sees afterwards who was in a lock.

## Limits

- A value that is older than the one at the theft and is typed in again as a new version looks fresh: only one fingerprint is kept.
- A key that the log did not know and that is *found at start* after a machine was taken out is not stale, although it may have been in the book
  before.
- `copies` counts machines that had the book, also when one of them was taken out later.
- A place above 15 and a key that is not in the list are left out of the last use.

## Tests

`keyring_openers_test` has who comes in, `keyring_out_test` who leaves and what is stale, `keyring_keys_test` copies, last use and start,
`keyring_relock_test` the numbers of the locks, `keyring_restart_test` the restart, the replay and the clock. `keyring_fuzz` mixes all events, also
false ones, and checks after each: every new opener had an agreed act for exactly its public part, the last machine and the paper stay, no
number is there twice, only a newer `set` makes a stale key fresh, a lock that is told again changes nothing; and now and then that a refold gives the same state.
