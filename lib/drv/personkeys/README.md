# lib/drv/personkeys: one key for each person; to erase a person is to destroy the key

Events are kept for ever, so names and mail addresses stand in them only sealed (`lib/fmt/personseal`), each person
with a key of their own. This package is the store of these keys: the only place that holds them and the only one that
draws them. It lies outside the event list. When a key is destroyed, no line of the list is changed and the texts can
never be opened again.

## The calls

The caller owns the `personkeys` struct (about 3.3 MB, so `static`). One thread uses it.

| Call | What it does |
|---|---|
| `personkeys_start(store, config)` | Reads both files, destroys again what the list names, and only then opens. After a failure the memory is wiped and every call answers `E_SHUT` |
| `personkeys_forget(store)` | Wipes the memory and shuts the store |
| `personkeys_make(store, owner)` | Draws version 1 for a number. `HELD` when there is a key, `ERASED` when it was destroyed: a number never gets a second key |
| `personkeys_change(store, owner)` | A new version for new texts. Older ones stay, because the event list holds texts sealed with them. After 8 versions `E_FULL` |
| `personkeys_destroy(store, owner)` | All versions go in one write. The number stays, without a key. The second time changes nothing and answers `OK` again |
| `personkeys_seal(store, label, text, sealed)` | Seals with the newest version and writes this version into the label. Draws the 12 random bytes itself |
| `personkeys_open(store, label, sealed, text)` | Opens with the version in the label |
| `personkeys_digests(store, address, marks)` | The digest of an address with each digest key, newest first: one, or two while the key is changed |
| `personkeys_digest_begin(store)`, `personkeys_digest_end(store)` | Second key in; old key out |
| `personkeys_erasures(store)` | How many destroyed keys are safe on the disk |

An owner is a sort (1 person, 2 invitation, 3 waiting) and a number from 1. Both together name a key, also in the list
of destroyed ones. There is room for 4,096 numbers of each sort, the destroyed ones included; the next one is refused.

**Person 0 is the installation.** Its key is made at the first start and is for names that belong to nobody: machines,
papers, shared keys. It can be changed. To destroy it is refused (`E_ARG`).

Opening has three different refusals. `ERASED`: the key was destroyed. `WRONG_KEY`: the store has no such number or
version. `DAMAGED`: the sum does not fit. The last one also comes for the label of another person or sort: a sum
cannot tell why it does not fit.

## The two files

Both are replaced as a whole by the file port: new file, sync, change of the name, sync of the folder. Mode 0600.
Numbers are written with the largest byte first. Bytes that are not used are zero, and a file with something there is
refused.

| | Store | List of destroyed keys |
|---|---|---|
| Head, 48 bytes | SHA-256 of all that follows (32), `peoplek1`, count of rows (4), zero (4) | the same with `peopleg1` |
| then | two digest keys of 40 bytes: number (2), zero (6), key (32) | |
| Row | 264 bytes: sort (1), number (4), count of versions (1), zero (2), 8 keys of 32 | 8 bytes: sort (1), number (4), zero (3) |

Rows ascend by sort and number. A destroyed key is a row with 0 versions. The list holds no key and no text.

## The rules

- **A key is synced before a text sealed with it goes out.** `make` and `change` answer `OK` only after the write. A
  key that was only seen after a start may still be lost with the power, because a file can be visible before its
  folder is synced. So the first call after a start that makes, changes, seals or digests writes both files again.
  Opening writes nothing, and so does a start that destroys nothing.
- **When the disk is full or fails**, nothing new is sealed or made (`E_FILE`); texts still open. A failed make or
  change leaves no trace in memory. The next call tries the write again.
- **A destroyed key is out of use at once**, also when the write fails. Then `destroy` answers `E_FILE`: call it again
  until it says `OK`. Only then is the person erased. The list is written first, so from the sync of the list on no
  crash brings the key back. After a failed `destroy`, every other call that writes brings the list up to date first.
- **Without the list the store does not open** (`E_LIST`). A missing store is `E_ABSENT`; a new one is begun only with
  `may_begin`. The caller sets it only when its event list is empty, because a new store cannot open an old text.
- **Nothing opened is stored.** An event, a log line or a blob holds the number of a person and at most the sealed
  text. This package cannot check it.
- **A saved state that holds an opened text carries `personkeys_erasures()`.** Any other number than that of the store
  means: throw the state away and make it again from the list. Compare after each start and each erasure.

## A new key for the digests

At the start of the application, before it lets anybody in:

1. `personkeys_digest_begin`: the new key is stored with the next number. `HELD` means that a crash left two keys: go on.
2. `person.sealed` for each person whose digest has another number, then `invite.sealed` for each open invitation. An
   open question for a new owner (kind 5) has the old digest as its subject: end it as withdrawn and ask again.
3. `owners.set` with the new number.
4. `personkeys_digest_end`: the old key is destroyed.

Until step 3 is done, make both digests of an address and compare only those with the same number. The caller decides
when to change: after a crash the rows and the number of keys show what is left. `personkeys_story_test` plays this with
a small list of its own and stops it after every file step and every event, twice in a row. It is not the code of the
application, which does not exist yet.

## Copies

- The store is never in the same copy as the event list. It has a set of its own in which nothing is older than 30
  days. The list of destroyed keys is kept beside it without an end.
- To bring back an older store, put the newest list beside it. `personkeys_start` destroys those keys again before
  anything can be opened.
- An older store lacks what was made after the copy: texts sealed with those keys cannot be opened. Numbers can also
  come twice: the next change of a person draws version 2 again though the event list already has a version 2 of the
  lost key (it opens as `DAMAGED`), and the next digest key can get a number that lost digests carry. So copy the store
  after each change, and after such a restore seal the persons and invitations anew.

## What stays after an erasure

- In the event list the sealed texts, which nobody can open, and the digest of the address. The digest tells something
  only to whoever has the key of the digests and knows the address already. It stops when that key is changed.
- The sort and the number, in both files.
- Copies of the store until they are thrown away, 30 days at the latest by the rule above.
- Perhaps old blocks on the disk. This package wipes keys in its memory. It cannot overwrite the old file: the disk
  frees its blocks and may keep the bytes until it uses them again.

## Tests

| Test | What it shows |
|---|---|
| `personkeys_erase_test` | Name, address and key are searched for as bytes in both files and in memory after an erasure; person 5 and invitation 5; no second copy of a key after a failed make |
| `personkeys_text_test` | Versions, sorts, limits, changed and cut texts, no random bytes |
| `personkeys_crash_test` | A crash and a failed write at each file step, with the simulated disk |
| `personkeys_late_test` | A folder sync that fails after the new name is visible, with real files |
| `personkeys_copy_test` | An older store, also after a destruction that failed at first; a missing or damaged list, a lost store |
| `personkeys_digest_test`, `personkeys_story_test` | The digest keys, and the change with its events |
| `personkeys_state_test` | A saved state from before an erasure |
| `personkeys_limit_test` | 4,096 of each sort |
| `personkeys_damage_test` | Every byte and every length of both files; impossible files with a right sum |
| `personkeys_events_test` | A sealed person fits `person.sealed`; the limits are those of the catalogs |
| `personkeys_fuzz` | Any bytes as a file, changed files with a right sum, and any order of calls, crashes and starts against a model |

The copies themselves and a loss of power on a real machine are not tested.
