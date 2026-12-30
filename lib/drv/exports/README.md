# exports: the export driver

`lib/drv/exports` makes a case's export, stores it and answers (task F542). It takes `export.write` and `export.drop`
from one system's outlet and pushes `export.written` back; the kinds are those of `lib/mod/export/catalog`. `lib/drv/root`
binds it with `ROOT_DRIVER_EXPORTS`; no program has rows for it yet, because House has no module that asks.

The text of an export never enters the event log. The log holds the request and the answer: length, hash and outcome.

| Part | Where |
|---|---|
| start, answers, the driver port | `src/exports.c` |
| making, storing, dropping | `src/exports_make.c` |
| files whose removal failed | `src/exports_owed.c` |

## What the root gives it

- `store`: a `media_store` on `<data>/exports`, with `part_bytes` of 1 MiB, its own `cap_bytes` (256 MiB) and
  `reserve_bytes` (the floor of the disk). It must not be the store of the uploads: `exports_init` empties it.
- `source`: a pure function and its context. The driver calls `make(context, ask, text)` once for a request. It
  writes at most `text->capacity` bytes (1 MiB), sets `text->len` and returns an `EXPORT_*` outcome. The root's
  function reads the selectors it needs from the host in this one call, so they all belong to the same moment.
- `mono`: the clock that says when a removal is tried again.
- `kinds`: the system and its kinds for the three entries.

## What happens

1. `export.write` of this start: `make`, then the file is stored under the SHA-256 of its content (0600), then
   `export.written` is pushed. The answer says `ok` only when the file is durable. The text is wiped from memory.
2. A failure is answered with its reason and leaves no file: no such case, too big, the store is full, no room on
   the disk, or disk (any other fault, and a source that breaks its contract).
3. `export.drop` removes the file at once. It can be repeated. A file the disk does not let go is put on a list of 64 and
   removed after a minute, or before the next export is written. While the list is full a new export is answered with disk.
   So it is after a file did not fit on the list, until the list is empty and no export is left in the directory: the driver
   does not know which files House still wants, so it removes none by guess. A staging file left behind after a failed
   sweep is owed too and swept after a minute or before the next export. `exports_owed` counts these files; the root says
   it in the log. A monotonic clock standing still or at its maximum only delays retries (accepted).
4. A delivery again, a request of an earlier start and one of a wrong length are ignored, without an answer.
5. When the store did not start, nothing is made: every request is answered with disk until the next start. A directory that
   could not be emptied is emptied again after a minute; until then every request is answered with disk, and the files in
   it count as owed. The driver takes every delivery, so a broken directory never holds up the other drivers.

Answers wait in the driver while the system's inbox is full, at most 8 and one in the inlet. A request beyond that is
not taken and gets no answer, so the module must not have more than 8 exports open.

## Restart

Nothing is resumed. Every start empties the directory. On `rt.started` the module ends every open export as unknown and
marks the finished ones as expired.

## What the module must do

- End its open exports at `rt.started`, and accept only an answer that carries the current `starts` and a stream it has
  open.
- Emit `export.drop` when an export expires (24 hours after the latest write of that hash) and when a case is erased.
- On an answer for a case erased meanwhile: emit `export.drop` for its hash and record no export.

A drop is never held back, not even when the same content was just written again: an export can be made again, and the
text of an erased case must not stay. Content that is written again while its removal is still owed belongs to the new
export and stays. (The store of the uploads has the opposite rule, see `lib/drv/media`.)

## Tests

| File | Proves |
|---|---|
| `tests/exports_test.c` | one request: made once, stored, answered; the text wiped; a missing case; 1 MiB and one byte more; a source that breaks its contract; the cap and the floor at the byte; a drop, also repeated; the same content twice is one file |
| `tests/exports_take_test.c` | foreign, repeated, short and old deliveries; a full inbox, the order of the answers and the limit; low disk space; wrong configurations |
| `tests/exports_crash_test.c` | the disk dies at every step of an export (10) and of a drop: the answer is true, and the next start is empty and works; a stop before the request is taken and before the answer is saved ends as unknown; a restart expires what was written |
| `tests/exports_owed_test.c` | a file that stays goes after a minute, or before the next export; the same content written again stays; a full list, and a file beyond it; a start that cannot empty the directory |

`tests/desk*.c` is a stand-in for the module: it asks, counts the answers and ends what is open at a start.
