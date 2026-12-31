# evfollow: read on in a raw event file while another process writes it

`evfollow` opens a `rawfile` event file for reading only, delivers every record of every closed group in order, and
returns `EVFOLLOW_NONE` when caught up. A later call continues from the last closed group. It never writes, locks, or
creates any file (no `.cut` and no `.poisoned`), allocates nothing, and uses no writable static data. All I/O goes
through `ports_kfs_t`. Depends on `lib/base/core`, `lib/base/ports` and `lib/rt/rawfile`.

## How it works

1. `evfollow_open` validates the arguments, checks that the file exists and has a valid 64-byte `rawfile` header,
   checks that `buffer_bytes` holds at least `group_max + RAWFILE_COMMIT_BYTES`, and either starts at
   `{64, 0, 0}`, validates a caller-supplied `from` place against the file, or starts `after` a byte offset at which the
   caller knows that a group ends. `after` needs no number and no checksum: both are taken from the file, by reading the
   header and that last group and nothing before it. A program that only wants what comes next begins there, however
   long the file is. `EVFOLLOW_PLACE` when no whole group ends at `after`; `from` and `after` together are `EVFOLLOW_ARG`.
2. `evfollow_read` looks at the size of the file and checks the current place against the file (below). Then it reads
   one window of at most `group_max + 40` bytes from the place on and delivers every closed group in it. Before the
   next window it looks at the size and the place again.
3. A group counts only when a valid COMMIT record closes it (`rawfile_parse`, matching `group_bytes`, `records`,
   `group_number`, and the header's `file_value`). Bytes of an open or torn group are never delivered.
4. For each closed group, `visit` receives every record of the group in file order with `record.group` set to the
   group's start offset and `synced_end` including the group's end. After the group is delivered, `place` moves to
   its end.
5. `evfollow_at` returns the current place. Passing a non-NULL `stop` place to `evfollow_read` stops cleanly at that
   exact group boundary with `EVFOLLOW_STOPPED`, or refuses with `EVFOLLOW_PLACE` before visiting any record of a
   group that would pass or mismatch `stop`.
6. `evfollow_resolve` calls `rawfile_resolve` to look up the origin of a `RAWFILE_RECEIVED` record into a caller
   window of at least `EVFOLLOW_ORIGIN_WINDOW_BYTES` (65,552 bytes, 8-byte aligned).

## Place and taken-back groups

An `evfollow_place` holds `{offset, group, crc}`: the byte offset right after the last closed group, its group number,
and a checksum of that group. The start of the file is `{64, 0, 0}`.

The checksum is made from the frame CRC of each record of the group and of its COMMIT: beginning with 0, each step is
the CRC-32C of the 8 bytes `{checksum so far, next frame CRC}`, little-endian. The CRC of the COMMIT alone is not
enough. A COMMIT holds only sizes and numbers, so a group that replaces another one with the same `group_bytes` and
`records` has the same COMMIT, byte for byte.

A place fits the file when the offset lies in the file, the 40 bytes before it are a COMMIT of this file with that
group number, the group it closes is whole, and the checksum is the same. `evfollow_open` with `from` answers
`EVFOLLOW_PLACE` when it does not fit. `evfollow_read` answers `EVFOLLOW_TAKEN_BACK`: the last sync of the writer
failed and it cut the group off. The caller goes on from an earlier place or from the beginning. When the writer stored
the very same group again, nothing changed and the reader goes on.

- Each `evfollow_read` reads the last group again, also when there is nothing new. That costs one group of reading for
  a quiet poll. Without it, a replaced group would stay unsaid until the next one is written.
- Only the last group is checked. A `rawfile` writer cuts back only the group whose sync failed, never an older one. A
  file whose older groups were changed by something else, with the last one left as it was, is not noticed.
- Two different groups have the same checksum once in 2^32.
- One `read_at` is taken as one state of the file. A writer that cuts back and writes anew while the bytes of one
  `read_at` are being copied is outside of what is checked.

## Results

| Result | Meaning |
|---|---|
| `EVFOLLOW_OK` | open or resolve succeeded |
| `EVFOLLOW_NONE` | caught up with what the file held when the call began; when the file became shorter during the call, the next call says whether a delivered group is gone |
| `EVFOLLOW_STOPPED` | reached the named `stop` place exactly |
| `EVFOLLOW_TAKEN_BACK` | the last delivered group is no longer in the file, or another one stands in its place |
| `EVFOLLOW_ARG` | NULL pointer, a name the port refuses or over 55 bytes, unaligned or too-small buffer or window, a record without an origin in `evfollow_resolve` |
| `EVFOLLOW_MISSING` | the file does not exist |
| `EVFOLLOW_PLACE` | `from`, `after` or `stop` does not fit the file or the current place |
| `EVFOLLOW_CORRUPT` | bad header, tail longer than `group_max + 40`, COMMIT frame with this file's value in a damaged tail, or undecodable record in a closed group; an origin that does not match in `evfollow_resolve` |
| `EVFOLLOW_REFUSED` | `visit` returned false (the follower is closed) |
| `EVFOLLOW_CLOSED` | the follower is not open |
| `EVFOLLOW_IO` | the port failed to say the size, or failed three times in a row to read. A disk port also fails once when the writer cuts the file during a read; the next try then sees the shorter file, and that is no error |

## What it does NOT do

- It does not write, truncate, sync, lock, or create any file or side file.
- It does not change `lib/rt/rawfile`.
- It does not enforce `RAWFILE_FIRST_GROUP_MAX` on an unclosed first group (a writer may write a first group up to
  `group_max`).
- It does not wait, poll on a timer, watch sockets, send records to another machine, or fold events.
- `rawfile_parse` currently parses format 1 records (where `RECEIVED` carries a payload copy); `evfollow_resolve`
  forwards directly to `rawfile_resolve`, which handles both format 1 copies and format 2 references (`payload == NULL`).

## Tests

| File | Proves |
|---|---|
| `tests/evfollow_whole_test.c` | every byte length before the final byte of an open group gives `EVFOLLOW_NONE` and zero records; every `simfs` crash step of `rawfile_commit` gives `EVFOLLOW_NONE` and either zero records (before the final step commits durably) or all records of the whole group, never a partial group; a foreign COMMIT is ignored; a COMMIT with mismatched `group_bytes`, `records`, or `group_number` returns `EVFOLLOW_CORRUPT`; a torn tail cut back and followed by a valid group succeeds; `evfollow_resolve` handles copies, references, corrupt CRC, `EVFOLLOW_ARG`, and `EVFOLLOW_CLOSED`; no storage steps are issued when reading |
| `tests/evfollow_place_test.c` | a taken-back group is said when its replacement has the same length and another record count, and when it has the same length and the same record count; the same group written again is no change; a flipped bit in each header byte, with and without a new header CRC; a file cut into its header; a tail of exactly `group_max + 40` bytes and one byte more; stopping at a named place (start, exact, pending, mid-group, past); saved place resume and refusal; a beginning after a named end has the same place as a reader that came there, and an end that closes no group is refused; open and read argument and error paths |
| `tests/evfollow_change_test.c` | on real files: the writer replaces the last group at every step of a read (before and after each look of the port at the size, so also between the size and the bytes of a read), and once more at every step after that; an open group is cut, or cut and written again, at every such step; a group seen before its last sync failed; a disk whose reads fail |
| `tests/evfollow_match_test.c` | 1,000 random files (clean, torn, truncated, corrupted), at least 100 of them longer than two windows, match `rawfile_open` (read-only) record by record, in end offset and in the `EVFOLLOW_CORRUPT` verdict |
| `tests/evfollow_process_test.c` | two processes: one writes 10,000 groups, and at every hundredth its last sync fails once after the COMMIT could be seen; the other one follows and ends with exactly the records of the file |
| `tests/evfollow_fuzz_test.c` | three written turns and 2,000 random ones through `evfollow_fuzz_model.c` |
| `tests/evfollow_fuzz.c` | libFuzzer entry point of the same model: writer and reader take turns; the reader's list is always a beginning of the writer's closed groups, or it said `EVFOLLOW_TAKEN_BACK` |

The two tests on real files use `lib/sim/stepdisk`, which is `lib/io/posix_fs` with a place to act between its steps. No
sync reaches the disk there: these tests are about what another process sees, not about a loss of power.
