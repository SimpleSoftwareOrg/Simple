# keyring library catalog

The `keyring` library catalog (`EV_SCOPE_LIBRARY`): which keys exist, which machines can open them, and the locked book they lie in.
It defines no kind numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field
never changes, a new event comes at the end. A range only grows, but the bytes of a text cannot grow where that raises the longest
tail: the hash of the entry contains the longest tail.

**No event has a field for a value.** A key is named, counted and marked by a fingerprint, and never shown.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others), so the events have longer names here
than in the plan.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `keyring.key_changed` | `key.changed` | 40 | name (104) | the key page; the place that keeps the logins |
| 1 | `keyring.key_used` | `key.used` | 24 |  | the place that uses the key: the first use at once, then at most once an hour |
| 2 | `keyring.key_stale` | `key.stale` | 16 |  | the module `keyring` |
| 3 | `keyring.opener_asked` | `opener.asked` | 24 | public part (2,560), name (104) | the module that takes the wish of a person (`access_ask`) |
| 4 | `keyring.opener_added` | `opener.added` | 32 | public part (2,560), name (104) | the module `keyring`, after the touch |
| 5 | `keyring.opener_removed` | `opener.removed` | 16 |  | the module `keyring`, after the touch |
| 6 | `keyring.book_lock_wanted` | `book.lock_wanted` | 16 |  | the module `keyring` |
| 7 | `keyring.book_locked` | `book.locked` | 48 |  | the driver that locks the book |
| 8 | `keyring.book_not_locked` | `book.not_locked` | 16 |  | the driver that locks the book |
| 9 | `keyring.book_copied` | `book.copied` | 48 |  | the driver that copies the locked book, once for each machine that has it |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `key_changed` | 0 `act` u64, 0 to 2^63 - 1; 8 `fingerprint` u8[8]; 16 `person` u32; 20 `version` u32; 24 `whose` u32; 28 `key` u16, not 0; 30 `action` u8, 1 to 6; 31 `form` u8, 1 to 2; 32 `name_bytes` u16, 1 to 104; 34 `name_held` u8, 1 to 2; 35 `seal_version` u8; 36 `seal_key` u32 |
| `key_used` | 0 `last_us` i64, 1 to 2^63 - 1; 8 `times` u32, not 0; 12 `version` u32; 16 `key` u16, not 0; 18 `place` u16; 20 `reserved` u8[4] |
| `key_stale` | 0 `version` u32; 4 `key` u16, not 0; 6 `opener` u16, 1 to 32; 8 `why` u8, 1 to 2; 9 `reserved` u8[7] |
| `opener_asked` | 0 `person` u32; 4 `machine` u16; 6 `replaces` u16, 0 to 32; 8 `public_bytes` u16, 1 to 2,560; 10 `name_bytes` u16, 1 to 104; 12 `kind` u8, 1 to 2; 13 `asker_class` u8, 1 to 3; 14 `name_held` u8, 1 to 2; 15 `seal_version` u8; 16 `seal_key` u32, 0; 20 `reserved` u8[4] |
| `opener_added` | 0 `act` u64, 1 to 2^63 - 1; 8 `person` u32, not 0; 12 `opener` u16, 1 to 32; 14 `machine` u16; 16 `kind` u8, 1 to 2; 17 `name_held` u8, 1 to 2; 18 `seal_version` u8; 19 `reserved` u8; 20 `public_bytes` u16, 1 to 2,560; 22 `name_bytes` u16, 1 to 104; 24 `seal_key` u32, 0; 28 `spare` u8[4] |
| `opener_removed` | 0 `act` u64, 1 to 2^63 - 1; 8 `opener` u16, 1 to 32; 10 `why` u8, 1 to 3; 11 `reserved` u8[5] |
| `book_lock_wanted` | 0 `number` u64, 1 to 2^63 - 1; 8 `openers` u32, not 0; 12 `why` u8, 1 to 3; 13 `reserved` u8[3] |
| `book_locked` | 0 `digest` u8[32]; 32 `number` u64, 1 to 2^63 - 1; 40 `bytes` u32, not 0; 44 `openers` u32, not 0 |
| `book_not_locked` | 0 `number` u64, 1 to 2^63 - 1; 8 `reason` u8, 1 to 6; 9 `reserved` u8[7] |
| `book_copied` | 0 `digest` u8[32]; 32 `number` u64, 1 to 2^63 - 1; 40 `machine` u16; 42 `reserved` u8[6] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `last_us` counts like the time in the head:
  microseconds since 1970.
- `act` is the number of the `acts.asked` that was agreed. In `key_changed` it is 0 when there was no touch: a key that the server
  renewed, or one found or missing at the start. `person` is 0 then, too.
- **Names** have at most 64 bytes; the length leaves room for 40 more. `name_held`: 1 plain, 2 sealed, as `lib/mod/members/catalog`
  describes it. Plain is right for a name that a program gives (a key from the list of known tools). A name that a person types in is
  sealed. `seal_key` says with which key, `seal_version` with which version of it:
  - **0, the key of the installation**: machines and papers always (no other number is taken), and keys and logins that belong to nobody
    (`whose` 0). It does not hang on the person who typed the name in, and an erasure never destroys it: people are numbered from 1.
    **So such a name should not name a person.**
  - **the number of a person**, the same as `whose`: a key or a login of their own. It goes when this person is erased.
- `fingerprint` is the one of `lib/fmt/keybook`: made with a secret salt, so nobody can guess the key from it. Zeros when there is no value.
- `key` is numbered from 1. The keys of the book and the logins share one numbering, because `key_used` and `key_stale` carry only `key`:
  a login never has the number of a key. `version` 0 means: not known. `whose` is the person the key belongs to, 0 for all.
- `action`: 1 set, 2 back, 3 removed, 4 renewed by the server, 5 found at the start, 6 missing at the start: the numbers of the key page
  (`lib/drv/keyserve`). `form`: 1 key, 2 login of an account.
- `key_used`: `times` is how often since the last such line; `place` is the application's own number of a place.
- **Openers** are numbered 1 to 32, and in `openers` opener n is the bit n - 1. A number is free again when its opener was removed and a book was locked without it.
  `kind`: 1 machine, 2 paper. `machine` is the number of the host, 0 is a number too; for paper it means nothing and is 0.
- `opener_asked` keeps the public part between the question and the touch, because `acts.asked` has no room for it and after a restart it
  must still be there. `replaces` is an opener, 0 for none. `asker_class` has the numbers of `lib/mod/acts/catalog`: 1 person, 2 agent, 3
  machine; `person` may be 0 for the last two.
- `why` in `opener_removed`: 1 gone, 2 stolen, 3 replaced; in `key_stale` 1 or 2 of the same. In `book_lock_wanted`: 1 an opener came in, 2 one
  was taken out, 3 one was replaced.
- `number` is the number of the book, which only goes up. `digest` is the SHA-256 of the locked file.
- `reason` in `book_not_locked`: 1 no paper opener, 2 the own opener is missing, 3 the number is old, 4 the program that locks failed, 5 the file
  could not be written, 6 the written file did not pass the check.

`lib/rt/evcat` checks the ranges; a lock without an opener is refused there. It cannot check one field against another: a paper opener
that names a machine, or a `seal_key` that is neither 0 nor `whose`, is for the module to refuse.

## State types

| Type | Bytes | Content |
|---|---|---|
| `keyring_keys` | 36,480 | 64 rows `keyring_key` (568): 32 of the book and 32 logins; `changed_seq` is the number of the last `key_changed` (for a removed key also of one that was told late), `uses` has the last use at each of 16 places, `copies` how many other machines have this version, `in_book` 1 when a book was locked after this version came, `stale` the reason or 0, `newest` the highest version there ever was, `values` the first `value_count` fingerprints the key had, each with its own reason or 0, `forgotten` 1 when there was no room for one, `forgotten_stale` the reason for those. `taken_out` is the worst reason why a machine was ever taken out. Behind them `book`, the same as `keyring_book`: one list cannot read another, and a copy counts only for the newest book |
| `keyring_openers` | 86,536 | 32 rows `keyring_opener` (2,704); `added_seq` is the number of the `opener_added` |
| `keyring_waiting` | 21,640 | 8 rows `keyring_asked` (2,704): openers that wait for a touch; `asked` is the number of the `opener_asked` |
| `keyring_book` | 120 | the last number and digest, and in `machines` the first `machine_count` machines that have it |

The first `count` rows are in use. A zeroed table is the empty one. State types are not part of the lock.
An application provides 144,776 bytes of static memory for them; its group, window and step hold no state (`lib/mod/members/catalog`).

## Files

`keyring.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/keyring/catalog`; `keyring_lock_test` holds it to the
catalog. `keyring_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range at
its edges.
