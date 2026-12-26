# lib/ds/keyuse

When was a key last used, and where, without a line for every use. Pure, whole numbers only, no clock. It never sees the value of a key.

The rows belong to the caller; a row is 32 bytes, and all zero is empty. `KEYUSE_ROWS` (1,024) is room for 64 keys and logins at 16 places.

| Call | Does |
|---|---|
| `keyuse_add` | counts one use of a key at a place, at a time in microseconds. `KEYUSE_PUSHED`: `pushed` holds uses that found no more room in the table, **and the caller must report them now** |
| `keyuse_take` | gives the next row to report, or false. The caller asks again until it is false: after each use, and with its regular tick |

`keyuse_report` has the fields of the event `keyring.key_used`: last time, how often since the last report, version, key, place.
Whoever writes the event sets its `reserved` bytes to 0.

## Rules

- **One row** is one version of one key at one place. A new version begins a new row; what is left of the old version is still told.
- **The first use** in a row is told at once. Further ones are told at most once an hour, with their number. A row without a new use is not told.
- **The hour** counts from the last report of the row and ends at exactly 3,600 seconds. When the clock was set back
  behind that report, a row with new uses is told at once and the hour begins anew.
- **The last time** is the latest one, also when two uses arrive in the wrong order.
- **A full table**: the row with the oldest last use leaves, the first of them when two are equally old. When it has uses that were not told, they
  come back in `pushed`. A row that comes again later counts as new, so its first use is told at once. Without any row each use is told.
- **A count** that has reached 4,294,967,295 is pushed out and begins at 1. So the numbers of all reports always add up to the number of uses.
- **Refused** (`KEYUSE_REFUSED`, not counted): key 0, and a time of 0 or below. `keyuse_take` gives nothing at such a time.

**After a crash at most the uses since the last report of each row are missing**, that is one hour when the caller asks regularly. A program
that ends in an orderly way asks with `INT64_MAX` as the time and so gets everything that is left; the table is not used after that.

## Tests

| Test | Covers |
|---|---|
| `keyuse_test` | each rule above by name |
| `keyuse_fuzz` | any uses at any times, with 0 to 7 or 64 rows: for each key, version and place the numbers of all reports add up to the uses; with room for all, two reports of a row are at least an hour apart, or the clock went back; nothing is written behind the rows |
