# keyring

`keyring.ring` is the pure module that knows which keys exist, which machines and which paper can open the book they lie in, and where a key
stands. **It never sees a value**: no event has a field for one. The events and the types of the lists are those of `catalog`. Files,
screens and the locking itself are the work of others.

| Part | Content |
|---|---|
| descriptor | `keyring_module`; state `keyring_state` (151,264 bytes), scratch 12,272 |
| `keyring.keys` | 32 keys and 32 logins: version, who changed it, last use at each place, copies, stale or not, and the fingerprints of up to 16 values with the mark of each; the worst reason why a machine was ever taken out; and the newest book again |
| `keyring.openers` | 32 openers with their public part |
| `keyring.waiting` | 8 questions with the whole public part, until the act has ended |
| `keyring.book` | number, digest, openers and copies of the newest locked book |
| `keyring.agreed` | acts that were agreed and wait for the clock, at most 64 |
| `keyring.run` | the lock that is wanted, the number of the newest book, how often a number was too old, for each number of an opener the worst reason why one left and from which book on it means the present one, the numbers that are not free yet, the second for which the clock is asked |
| `keyring.choice` | set by the application at the start and never changed: how many copies are wanted, or *alone* |
| slots | the ten of the catalog in their order, `acts.asked`, `acts.ended`, `acts.accepted`, `clock.tick`, `clock.wake` |

## Handler and fold side by side

The handler sees the state before its event. What it writes is folded in the same step, in the order given here.

| On | Handler | Fold |
|---|---|---|
| `key_changed` | nothing | `keys`: refused when the name does not fit, the form is another or the version is not newer (version 0, *not known*, and *missing* always count); otherwise the new version, *here only*. *Stale* goes only with a new value, and comes again with an old one. When only the version is too old, the value is *told late* (Rules). A mark that a value gets here goes to every key that has the value |
| `key_used` | nothing | `keys`: number added up; time and version of the latest use at this place, in whatever order the reports come |
| `key_stale` | nothing | `keys`: the mark for the key and for every value it had, when we wrote it and the version is still the same |
| `opener_asked` | 1. no more than 8 open questions, the parts fit. 2. may this opener come in, and is a number free. 3. `acts.asked` | `waiting`: 1. questions that got no act go. 2. the same check of place and parts. 3. the question with its public part |
| `opener_added` | nothing | `openers`: the row, when we wrote it, there is room, and neither machine nor public part is there already. `run`: from which book on the number means this one |
| `opener_removed` | nothing | `openers`: the row goes, when we wrote it and it may leave. `run`: why this number left, and that it is not free. `keys`: the worst reason, a replaced paper left out |
| `book_lock_wanted` | nothing | `run`: number, openers and why, when we wrote it |
| `book_locked` | 1. is it the newest book told again; then nothing. 2. `key_stale` for every key of the form `key`, removed ones too, when a machine that was taken out is still in it. 3. is its number higher than that of the newest book; when not, no more. 4. `book_lock_wanted` when its openers are not those of the list | `keys`, `book`: 1. is its number higher. 2. the new book without copies. 3. every key of the form `key` that stands there is in it. `run`: 1. the same check. 2. its number, and the tries begin again. 3. numbers it does not name are free, when it has at least the wanted number |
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
  text gives the number of the machine and the *short form*: the first ten bytes of the SHA-256 of the public part, in five groups. It must
  be compared with what the new machine shows. When the act is agreed, everything is computed again from the state and compared.
- `acts.accepted` counts, not `acts.agreed`. An act is done at a later `clock.tick`, never after its end, one at each tick.
- **`opener_added`, `opener_removed`, `key_stale` and `book_lock_wanted` without a cause change nothing.** A driver's event has none. No
  route and no other module may bring these four in: from there they would have one.
- A machine that asks for itself is refused, except the very first while there is no opener, and it needs the touch too. It may also ask for
  the first paper. A machine or a public part that is there already is refused.
- **The last machine and the paper stay.** Paper is only replaced: the new one comes in first, the old one leaves in the same step. For that
  one of the 32 places must be free. A second paper beside the first is refused.
- **A machine that was taken out** (*gone* or *stolen*) is out of the next lock at once. A key that was there while the machine was an
  opener is stale until a new value is set. **Taking the machine out alone does not help: who has an old copy of the book and that machine
  still opens the old copy.** Only new values at the places that gave the keys help.
- **What was first is decided by the log, never by the clock**: a time can be unknown, and a clock can be set back. When a machine is
  taken out, only a key that was removed or missing before it came in is not stale.
- **The mark belongs to the value, not only to the key.** A theft marks every value the key had until then, also those that are not in use.
  When the fingerprint of a marked value returns, by whatever action, the key is stale again: after *back*, after an old copy of the book
  was put back, and also under the number of another key.
- **A value that is told late is remembered too.** Late is a change with a version that is not higher than the present one. Version, name
  and copies stay. The row takes the fingerprint: without a mark before any theft, and with the worst reason after one, because nobody can
  say from which side of the theft it is. **This holds also for a value that the row knows and shows as fresh**: it was `set` again after the
  theft, and now the log hears that it was there before. When it is the present value, the key is stale. A key that is removed now had this
  value at the moment it was told, so the theft of a machine that came in before that marks it. A present
  value that did not come by `set` (*renewed*, *back*, *found at start*) takes over the mark of a value that is told late: it may have been
  renewed from it. This is the safe side: it also marks one that was never renewed, and a new value ends that. A late *removed*, and the
  present value told again with the present version, change nothing.
- **A value that comes with a version below the highest one there ever was is treated in the same way**, as after an old copy of the book was
  put back: after a theft it is stale, also when the row knows it as fresh. So an old copy from after the theft makes the key stale too; a new
  value ends that.
- **A mark that comes with a `key_changed` goes to every key that has the same fingerprint now**, and, when it is new or worse for that
  value, to every key that had the fingerprint before and whose last change was not a `set`. This holds also for a key that is removed or
  missing now: only a new value that is `set` is fresh then.
- A stale key becomes fresh only when a value was `set` (1), its version is higher than each one before, also than those from before a lost
  book, and its fingerprint is not zero and has no mark. A value that comes while the key is stale and does not make it fresh gets the mark
  too.
- After a machine was taken out, a value the log does not know is stale when it comes *back*, is *found*, has no fingerprint or a version
  that is not new. What the server *renews* with a new version is as fresh or stale as the value before it, and stale when the log knows
  none.
- **When there is no room, the safe side is stale.** 16 values are remembered for each key; those without a mark make room first. When one
  was forgotten that may have been in the book of a stolen machine, no value the module does not know makes this key fresh any more, nor any
  other key with the same name: a new number alone does not help. A login that the server renewed so often that it had more than 16 values
  before a theft is such a case. It then needs a new number **and a new name**. Names are compared byte by byte as they are held, so this
  does not reach a sealed name (Limits).
- When a lock still names a machine that was taken out, all keys of the form `key` are stale again, also those set in between and those that were removed, and
  the lock is wanted anew. A removed key is never left out: a lock can be told late, so its place in the log does not say what was in the
  book.
- This holds also for a book with a lower number that is told late, and for another book with the number of the newest one: they mark and
  change nothing else. So an old book with that machine that is told a second time can mark a fresh key. Only the newest book told again
  changes nothing.
- **The number of an opener that left is given again only after a book with at least the wanted number was locked without it.** A book from
  before the new opener came still means the old one. When no number is free, no question goes out; `keyring_door_of` says so before, and
  `keyring_door_text` gives the words for the person. An act that was agreed too late ends as *failed*.
- A lock is wanted only when there is a machine and a paper. Its number is one higher than the last; after *old number* 2, 4, 8 and so on.
  Other reasons are not tried again before the next start.
- **A key is done when it is on another machine.** `keyring_safety_of`: *here only* until `book_copied` came for a book that was locked
  after the key changed, *copied* from then on. `copies_wanted` 0 without `alone` counts as 1. An application on one machine sets `alone`,
  and the state says *alone by choice*.
- **The book of this module holds only the form `key`.** `book_locked` and `book_copied` say nothing about a login, so its safety is *not
  known* here, until events of its own come at the end of the catalog (#1399). A theft marks logins all the same. That a login is not stale
  means only that a new one came after the machine was taken out.
- `keyring_at_start` compares the version in the book with the state: *found* or *missing at start*, as the key page does it. The page
  writes the event.
- When all 32 places of a form are taken, a new key takes the place of the one that was removed first and never had a mark. When there is
  none, it is not recorded.

## What it asks of others

- The driver that locks writes `key_changed` before the `book_locked` that has the key. The other way round the key stays *here only* until
  a book with a higher number is locked.
- Every key whose `key_changed` stands before a `book_locked` is in that book.
- The driver locks with the number of `book_lock_wanted` and the openers that stand beside it.
- `keyring` and `acts` live in one system: the reference of an act is the number of an event in the same log, and an act that was agreed is
  only done here.
- When the book has a lower version than the log, the page writes *missing at start* first and then *found at start* (`lib/drv/keyserve`).
- Version numbers go on after a lost book. When they begin again at 1, a stale key stays stale until they have passed the old ones.
- Before it locks, the driver compares the openers of `book_lock_wanted` with the list. The module only sees afterwards who was in a lock.

## Limits

- A removed key whose place is reused is not marked when a machine is stolen later, or when a lock that names one is told late. When it is
  `set` again after that with a value from before, it looks fresh.
- **A sealed name is other bytes each time it is sealed**, so the module cannot see that two of them are the same. A stolen value that was
  forgotten (more than 16 values) and is `set` under a new number with the same name, sealed anew, looks fresh. The same holds when a key
  changed its name after the value was forgotten, or when a value that found no room was told late under an older name. A stolen value that is
  still remembered is found in all these cases. To treat every sealed name as the same would leave no way to make any of them fresh.
- A late lock marks keys, not logins. A login that has the name and the value of a key is marked when that value comes again, not at once.
- Only fingerprints can be compared. A fingerprint depends on the name of the key and the salt of the book. So a stolen value that is `set`
  again under another name, or in a book that was begun anew, looks fresh. So does one that the log was never told of.
- A key that found no place is not recorded and not marked by a theft. When it gets a place later, with a value from before, it looks fresh.
  The same holds for the value of a change that is refused because the form is another or the name does not fit.
- A value that was renewed, and is no longer the present one when the value before it is told late, keeps the mark it had. So does
  a renewed value that was `set` again, by hand, before that. Under another key, a renewed value is not marked either when the
  value before it found no room there.
- After a lost book, a value that the row knows as fresh and that comes with exactly the highest version looks fresh, though that version was
  another value before.
- A paper that was replaced marks no key, although it opens old copies.
- A machine that was taken out and comes in again with a touch is an opener like any other: the person decides that it is safe.
- `copies` counts machines that had the book, also when one of them was taken out.
- A place above 15 and a key that is not in the list are left out of the last use.

## Tests

`keyring_openers_test` has who comes in, `keyring_out_test` who leaves and what is stale, `keyring_again_test` values that return,
`keyring_numbers_test` the numbers of the openers, late books and logins, `keyring_keys_test` copies, last use and start,
`keyring_relock_test` the numbers of the locks, `keyring_restart_test` the restart, the replay and the clock. `keyring_fuzz` mixes all
events, also false ones, and checks after each: every new opener had an agreed act for exactly its public part, the last machine and the
paper stay, no number is there twice, only a newer `set` makes a stale key fresh, no value that a machine taken out could open is shown as
fresh, also not under another key with the same name, no value that was told late after a theft, or with a version below the highest one, is shown as fresh, also not under another key with the same
name, a lock that is told again changes nothing; and now and then that a refold gives the same state.
