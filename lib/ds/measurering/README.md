# lib/ds/measurering

The last minutes of records in the caller's memory, the oldest forgotten first. Pure: no file, no socket, no clock, no
allocation, no writable data of its own, one thread. It knows nothing of what a record means.

| Part | Content |
|---|---|
| `measurering_init` | an empty ring over 64 KiB to 64 MiB of the caller; false for another size, and such a ring takes nothing |
| `measurering_add` | drops the oldest records until the new one fits, and says its number; 0 when it has more than 1,024 bytes |
| `measurering_after` | a walk that begins behind a number; 0 means "I have read nothing" |
| `measurering_since` | a walk that begins at the first record not older than a time |
| `measurering_next` | copies the next record into the caller's 1,024 bytes and goes on by one |

| Answer | `after` | `since` | `next` |
|---|---|---|---|
| `MEASURERING_FOUND` | a newer record is there | such a record is there | `record` and `bytes` are filled |
| `MEASURERING_END` | the number is that of the newest one | none; the walk waits at the end | nothing newer yet; ask again with the same walk |
| `MEASURERING_GONE` | the next record is overwritten | never | the same, since the last call; `record` is not filled |
| `MEASURERING_NOT_GIVEN` | this ring never gave that number | never | never |

- **Cost.** A record takes its bytes and 16 more: 64 MiB hold about 140,000 records of 456 bytes or 1.4 million of 32.
- **The order is the number, the time is only a mark.** Numbers begin at 1 and rise by one. A clock that goes back loses
  no record and changes no order. Behind the record that `since` finds there may be older ones.
- **A slow reader is told.** With `GONE`, `walk.missed` says how many records are lost, and the walk stands before the
  oldest one held.
- **Another start.** Every new ring begins at 1 again. `NOT_GIVEN` shows only a number that is too high: a small number of
  an earlier start looks like a good one, so the caller needs a mark of the start beside it.
- **A walk** is a value of the caller, any number of them for one ring. It stays good while records are added.
- **Time.** `add` and `next` touch one record, an `add` also the heads of those it drops. `after` and `since` read the
  heads from the oldest on: call them once and then keep the walk.
- **The bytes of a new record** must not lie in the storage of the ring.

`tests/measurering_test.c` covers what is kept and dropped, `tests/measurering_walk_test.c` each answer of a walk.
`tests/measurering_random_test.c` compares 40 random rings with a plain list that is cut to size;
`tests/measurering_fuzz.c` does the same with any order of adds and walks.
