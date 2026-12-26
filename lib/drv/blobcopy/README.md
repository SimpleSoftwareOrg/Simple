# blobcopy: a group counts as copied only when its large files are there too

Tracks files named by events in one or more event lists, fetches missing ones from the writer, and reports up to which place all named files exist locally.

## How it is called

1. Call `blobcopy_init`, then `blobcopy_source(list, machine)` to set who writes each list. `BLOBCOPY_HERE` means this machine writes it: nothing is asked and missing files are reported as missing. Before the first call the source is `BLOBCOPY_NOBODY`.
2. After a start, walk the whole list in file order: call `blobcopy_look` for each record, `blobcopy_passed(list, end)` after each group, and `blobcopy_look_over(list)` at the end. Then do the same for each new group. `BLOBCOPY_LATER` and `BLOBCOPY_DISK` mean retry the same record later; repeating a record is safe while it fits in the open table (repeats past the 1,024 cap increment `above` again).
3. Call `blobcopy_turn(now_ms, frames)` at least every 100 ms and after each frame. `frames` limits how many frames may leave now. Events go first: while a group waits for the wire, pass 0.
4. Pass each accepted `ask` and `part` frame to `blobcopy_frame(machine, frame)`.
5. `blobcopy_complete(list)` gives the last place up to which all named files exist locally; the writer uses the smaller of this place and the list place. Kinds that need no copy never ask, so a large file does not hold them back.
6. `blobcopy_missing(list, files, room)` returns how many files of the list are missing and writes the first `room` of them to `files`.
   - In the set: files that are absent where the list is written, that the writer does not have (also while they are asked for again), or that are too large. The number also has the events counted above the 1,024 open files; these have no entry in `files`.
   - Not in the set: files still on their way, also after `DIFFERS` or `DISK`. They hold back `blobcopy_complete` only.
   - Before `blobcopy_look_over(list)` the answer is always 0 and means "not looked yet". After it, 0 means "nothing is missing"; files may still be on their way. The caller remembers its own `blobcopy_look_over`; `blobcopy_complete(list) > 0` also proves that the look is over, but 0 there proves nothing (an empty list gives 0 too).
7. Call `blobcopy_cut(list, place)` when a tail of the list is put aside. When the first event counted above the 1,024 lies before the cut, all events counted so far stay in the number of `blobcopy_missing` until the next start or a cut at or before that first event: the number can then be too high, never 0 by mistake.

## Row table

Each `blobcopy_row` maps `(list, system, kind)` to a SHA-256 digest offset, an optional byte-size offset (`BLOBCOPY_NO_SIZE` when absent), a target folder index, and a POSIX file mode. The caller supplies the rows; the driver does not depend on any event catalog.

## Answers of `blobcopy_look`

| Answer | Meaning |
|---|---|
| `BLOBCOPY_OK` | Accepted (no matching row, regenerable, all-zero digest, already present, already open, queued, or counted above the cap) |
| `BLOBCOPY_ARGUMENT` | Unknown list, NULL event, or NULL bytes with non-zero length |
| `BLOBCOPY_SHORT` | A matching row reaches past `event->length`; nothing changed |
| `BLOBCOPY_LATER` | Open table is full and at least one file waits to be fetched; retry later |
| `BLOBCOPY_DISK` | Storage probe failed; retry later |

## Notifications (`tell`)

Five flags, each told once per event, and again only after a new source:

| Flag | Meaning |
|---|---|
| `BLOBCOPY_SAYS_MISSING` | Source is `HERE` and the file is absent |
| `BLOBCOPY_SAYS_GONE` | Writer answered `whole = 0` for a non-empty digest |
| `BLOBCOPY_SAYS_DIFFERS` | Three full transfers failed SHA-256 verification |
| `BLOBCOPY_SAYS_TOO_LARGE` | Reported file size exceeds `room_bytes` |
| `BLOBCOPY_SAYS_DISK` | Part staging, read-back, or final `replace` failed |

On the wire, `part` with `whole == 0` means "I do not have it" (only the empty-file SHA-256 `e3b0c442...b855` may be stored as 0 bytes).

## Limits and trade-offs

- At most 4 concurrent transfers, of which at most 3 are large (> 1 MiB); one slot stays free for small files.
- At most 1,024 open missing files across 4 lists, 8 folders, 16 rows, and 32 queued asks.
- Files above `room_bytes` (up to 256 MiB) are never copied: the storage port has no rename, so a file is committed by one `replace` from memory, and the list stays incomplete at its place, which is told.
- A turn that finishes a large file reads, hashes, and writes it whole; choose `room_bytes` so this fits into the caller's pauses.
- Nothing here notices a file that rots on disk after it is stored under its digest name.
- Files beyond 1,024 open missing entries are only counted (`above`) and looked at again at the next start.
- Not here: files that grow (`tailcopy`), deleting old files, copies outside the house.

## Tests

| Test | What it checks |
|---|---|
| `blobcopy_look_test` | Completeness gating, nothing complete and no missing file given before `look_over`, full missing set after restart, recovery, overflow counting, full table backpressure, short events, zero digests, `cut` (of its own list only), new writer, a disk error while probing (look, turn, new writer) never counts as a file that is there, an event above the cap holds its own list back (the first of several, also after a cut), two lists with one file at the same place, one event with two files (also when only one place is free), `init` validation |
| `blobcopy_fetch_test` | Alternate event rows, cut/resume within one piece, corrupt byte retry (also in a file of more than one window) and `DIFFERS`, one digest named for two folders, duplicate parts, `GONE` once while staying in missing set, empty file, `room_bytes` limit, full disk retry |
| `blobcopy_order_test` | Large file does not block non-file events but blocks later file events, `made_again` skipping, small-before-large scheduling with 3-large cap, zero-frame turns, shared digest across events and lists |
| `blobcopy_death_test` | Crash at every `parts` and `documents` disk step leaves no half file under a good name and resumes cleanly |
| `blobcopy_fuzz` | Random fault, frame, crash, and source sequences with disk-level invariants and full convergence |
