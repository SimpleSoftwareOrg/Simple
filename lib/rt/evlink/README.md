# evlink: links between systems, OPEN and IMPORT records, the model cursor

`evlink` keeps, for one raw event file, the routes between the systems of an application, one link cursor per target
system, the import state and the outlet sets the file stored. A host (`evhost`) feeds it every visited record during
recovery (`replay` false), then calls `evlink_begin`, writes the OPEN body of `evlink_body`, and peeks and takes
routed records as link inputs. A verification replay (`evreplay`) feeds it the same records with `replay` true; it
then builds its routes from the OPEN records alone and checks every RECEIVED record against a model cursor. It does
no I/O of its own beyond `rawfile_next` on the file it is given, allocates nothing and has no writable data outside
the `evlink` value. `evlink.h` is section 3.9 of `plan/wave5/runtime.md` with the two additions of the T518b row of section 13 (`EVLINK_DROPPED` and `evlink_dropped_at`), those of F500 (`EVLINK_UNSAFE`, the future and ahead fields, `evlink_is_future`, `evlink_ahead_covers` and the two counts), and those of saved links (`EVLINK_SAVED_VERSION = 2`, `EVLINK_SAVED_MOST = 33352`, `bool begun` replacing one byte of `dropped_reserved`, `evlink_save` and `evlink_load`), and those of the noted search (`EVLINK_LATER`, `evlink_allowance`, `evlink_peek_within`, `noted_end`, `takers`, `takers_after` and three offsets of each target).

Source files, by concern: `src/evlink_bytes.c` (little-endian loads, bounds-checked body reader and writer),
`src/evlink_decl.c` (systems, routes, catalogs and outlets of the build), `src/evlink_body.c` (`evlink_body`),
`src/evlink_open.c` (OPEN body walk and checks), `src/evlink_identity.c` (names and catalog heads, section 8.5),
`src/evlink_heads.c` (the caller's table of catalog heads),
`src/evlink_adopt.c` (taking a checked OPEN), `src/evlink_routes.c` (route tables, `evlink_begin` placement,
`evlink_routed`), `src/evlink_dropped.c` (the removed-route search of `evlink_begin`, `evlink_dropped_at`), `src/evlink_history.c` (route history: markers, rewind, done mark), `src/evlink_ahead.c` (future systems and ahead catalogs of a newer file), `src/evlink_cursor.c` (`evlink_peek`, `evlink_peek_within`, `evlink_take`, `evlink_pending`), `src/evlink_note.c` (what the fold notes for the search), `src/evlink_model.c`
(RECEIVED in both modes), `src/evlink_import.c` (IMPORT marks), `src/evlink_save.c` (`evlink_save`), `src/evlink_load.c` (`evlink_load`),
`src/evlink_load_parts.c` (saved-state section checks and loaders), `src/evlink_links.c` (`evlink_init`,
`evlink_apply`, `evlink_begin`, accessors, `evlink_prior_outlet`).

Routes are kept as indices: `from` and `into` of `evlink_route` are system indices (0-based, as in `evplan`); the
body stores system numbers (index + 1). A `since` of `UINT64_MAX` means not placed yet.

## OPEN body

All fields little-endian; the reader checks every length in 64 bits before it reads.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n`, 0 to 16 |
| 2 | 2 | route count `r`, 0 to 512 (a build before the raise of 2026-12-22 takes 0 to 256) |
| 4 | 4 | zero |
| 8 | 8 | start number: the count of OPEN records in the file, this one included |
| 16 | 64 + 40c + round8(2o) per system | the systems, in index order (below) |
| after the systems | 16 per route | the routes, in this build's declaration order (below) |

One system:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 48 | name, zero-padded, at most 47 bytes |
| 48 | 8 | link position: the offset its cursor examines next |
| 56 | 2 | catalog count `c` |
| 58 | 2 | outlet count `o` |
| 60 | 4 | zero |
| 64 | 40 per catalog | `u16` scope, 2 zero, `u32` entry count, 32 bytes chain head (`evcat_head`); scopes in order 0, subsystems, 15 |
| 64 + 40c | round8(2o) | `o` outlet kinds (`u16`, declaration order, `rt.step_refused` not listed), zero-padded to 8 |

One route: `u16` from system number, `u16` from kind, `u16` to system number, `u16` to kind, `u64` since.

Sizes, pinned by `evlink_body_test`: no systems and no routes is 16 bytes; the demo shape (kiosk with three
catalogs and four outlets, tally with two catalogs, four routes) is `16 + 192 + 144 + 64 = 416`, a record of 432;
the largest (16 systems with 47-byte names, 7 catalogs and 256 outlets each, 512 routes) is
`16 + 16 × 856 + 8,192 = 21,904`. A body above `cap` or above `RAWFILE_MAX_BODY_BYTES` writes nothing and returns 0.

## IMPORT body

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n`: 0 for a begun mark, at most 16 for an ended one |
| 2 | 2 | state: 1 begun, 2 ended |
| 4 | 4 | zero |
| 8 | 8n | ended mark: last imported `seq` of each system |

| Record | Accepted when | Else |
|---|---|---|
| begun | `n` 0, body exactly 8 bytes, record at byte 64 in the group at 64, no IMPORT or OPEN before | `CORRUPT` for the body, `ORDER` for the place |
| ended | body exactly `8 + 8n`, a begun mark before, no OPEN since, first record of its group | `CORRUPT`, `ORDER` |
| any record after an ended mark in its group | never | `ORDER` |

The ended mark sets `import_end = offset + size + 40`, the end of its group after the COMMIT. The `seq` values are
not checked here (recovery and replay check them against the stored records). A state other than 1 or 2 is `CORRUPT`.

## Checks of an OPEN record (`evlink_apply`)

In order; nothing changes unless every check passes.

1. Walk: counts within the caps, zero fields zero, scopes strictly rising and below 16, system numbers of routes in
   `1..n` with from ≠ to, no bytes after the last route (`CORRUPT`).
2. Head: `n` below the count an earlier OPEN listed (`SYSTEMS`); in replay mode also `n` above the build's system
   count (`SYSTEMS`); start number other than the previous one plus 1 (`CORRUPT`).
3. Each system the build has: its name is the build's name of that index (`SYSTEMS`); each listed catalog that
   exists in the build and is not longer than it has `evcat_head` of the stored length equal to the stored head
   (`CATALOG`); a listed catalog the build lacks, or one longer than the build's, is ahead (below; replay: `CATALOG`);
   the position is 8-aligned and in `[max(64, import_end), record group]` (`CORRUPT`). Each system past the build's
   count (recovery only, below): framing only.
4. Each route: `since` in the same bounds (`CORRUPT`). In `[64, import_end)` (route history, below) a position is kept
   only for a target with an open marker in this OPEN, a `since` only for a target with any marker row (a closed
   history leaves its route and marker at 64), else `CORRUPT`.
5. Replay only: for every target the model knows, no routed record lies between its model position and the stored
   position (`SKIPPED`).
6. Adopt: start number, positions (recovery: the stored one; replay: the model's own, moved back only to the stored
   one of a target with an open history marker in this OPEN, see Route history), routes
   (recovery: matched to this build's routes by the tuple, unmatched ones stay unknown; replay: the stored table),
   outlet sets (`latest` copied to `prior` first when a step group came since the previous OPEN).

## Where a route and a target start (`evlink_begin`)

`E` is the synced end before the OPEN group is written. Routes are placed first, then targets.

| Case | Route `since` | Target position |
|---|---|---|
| route listed in the last OPEN (same tuple) | kept | kept, moved past the origin of every later RECEIVED |
| new route into a target the last OPEN listed | `E` | kept |
| new route into a target the last OPEN did not list | `E` | `E` |
| backfill route into a target the last OPEN did not list, no OPEN after an import | `max(64, import_end)` | smallest `since` of its backfill routes |
| backfill route into a target the last OPEN did not list, a converted file opened before | `E`, then route history (below) | `E`, rewound to 64 by route history |
| backfill route into a target the last OPEN listed, route not listed | `E`, then route history (below) | rewound to 64 by route history |
| backfill route listed in the last OPEN with `since` above `max(64, import_end)` | kept, then route history (below) | rewound to 64 by route history |
| backfill route listed in the last OPEN with `since` at `max(64, import_end)` | kept, like any listed route | kept |
| first OPEN of a converted file | every route and target is new, so `E` (after the ended mark) | `E`, or `import_end` for backfill |
| begun mark without an ended mark | refused, `EVLINK_IMPORT`, nothing changes | |

After placement `evlink_begin` ends finished route histories, then starts new ones (next section).
`evlink_begin` in replay mode is `EVLINK_ARG`, as before. It grows `starts` by 1; `evlink_body` writes that number.

## Route history: a backfill route into a listed target

A backfill route `R` (A → B) into a target B that is already listed gets the records of its `from_kind` that came
before `R` routed them, once, after B has taken everything else.

Who may set the flag: only a fact route (an event that states what is now true of a key, such as a person added or a
calendar event set) whose target folds it idempotently by key and keeps, per key, the value with the highest source
number (`ev_source_seq` of `lib/rt/evcontract/evsource.h`); time only sets now. The number is the order in which A
wrote the facts; a time is not, because a clock can jump ahead or be set back. History arrives after records B already
folded, from `R` itself (the newer values of the same keys) and from other routes, so a target that folds in arrival
order would end stale. A
request-like route (a call, an ask, a verdict: anything a target acts on once) must never be flagged: its history
would act on old requests again. `ev_entry` has no request marking yet, so `evlink` cannot refuse such a flag; the
reviewer of the lock diff does (each backfill route has a `backfill` line in the club's shape lock).

Rule for every new flag: the build that first flags a route may deploy only after a build with route history (this
section) is live with `reason=ok`. A file that has had route history cannot be opened by an older build (below), so
the deploy gate reports the flagging deploy as one-way (`oneway=yes`) and refuses it while the live build is older.

The history marker. `evlink_begin`, for each listed target B with no open marker, takes every backfill route `R` of the
build into B whose `since` `S0` is above the floor `max(64, import_end)` (a new route is placed at `E` first). With `P`
B's position after recovery, it adds a marker row per such route and moves B's position to 64, the first record: the
history includes the imported range. The marker row is `from` = R's `from`, `from_kind` = R's `from_kind`, `into` = B,
`into_kind` = `0xFFFF` (no kind), `since` = `P`, the gate. No other `since` changes, but for `P` = 64 (below). A marker is open while its own
`since` is above 64.

The imported range. Ordinary links never start below `import_end`: the import carried its own deliveries. A route
listed after the import (`S0` above the floor) had nothing delivered from the range, so its history takes the range's
records too; a route already listed at the import end (`S0` at the floor) starts no history, so the import's own
deliveries are never repeated. A target listed for the first time after the import's first OPEN is no different: its
backfill routes are placed at `E` and start history at once, so a new system takes the imported facts too. A target with an open marker may hold a position in `[64, import_end)`, and a target
with any marker row RECEIVED records with origins there; any other target may not (`CORRUPT`).

A target that took nothing. When `P` is 64 (B was listed in the first OPEN of a file without an import and has taken no
record since), nothing lies before the gate and B takes every record from 64 on in file order. The marker is then written
closed and R's `since` is 64: the rows a finished history leaves, so R's earlier records are ordinary ones.

| Stored marker `since` | Stored `since` of its route | Meaning |
|---|---|---|
| above 64 | any | open: the history runs up to this gate |
| 64 | 64 | closed: finished, or B had taken nothing |
| 64 | above 64 | closed: the route was retired and listed again (below), or a build before the fix of 2026-12-22 closed it at once because `P` was 64 |

The builds before and after that fix read these rows alike, so either opens a file of the other. A closed marker is never
opened again, on purpose: a history that such an earlier build closed stays undelivered, because a file must not deliver
old records when only the build changed (`evlink_gate_test`).

Routing while B has an open marker (gate `P`): a record at `p` goes to B through route Q when `since(Q) <= p` and
`p >= P`, or when Q has an open marker and `64 <= p < since(Q)` (the history). `rt.step_refused` goes to B only at
`p >= P`. So R's records before `S0` arrive once; R's records in `[S0, P)`, which R had delivered already, and every
other route's records and refusals before `P`, which B had taken already, are not routed again. When B lagged
(`P < S0`) R's records in `[P, S0)` are history too, so none is lost.

Done mark. At a later `evlink_begin`, when B has no routed record left before the gate, each open marker into B is
closed: its own `since` and its route's `since` become 64. Recovery leaves the position at the end of the last delivered history
record, so the check reads on from there to the next routed record (one read up to the gate, once) and moves the
position to it. The marker row stays in every later OPEN: a closed marker routes nothing and never opens again, and
a flagged route with a marker row, open or closed, starts no history, so history never runs twice. A route retired
and listed again later is placed at `E` like any new route: its old closed marker stays shut, it gets no second
history (that would repeat what it delivered before), and its records from while it was retired are not delivered. A crash in the catch-up starts again from the recovered position.
A build without the flag but with route history goes on with the catch-up the marker describes.

Older builds. To a build without route history a marker is a route between a known kind and a known system that the
build lacks: `evlink_begin` refuses it (`EVLINK_UNSAFE`, `cannot open the event file: EVHOST_LINKS`), and the deploy
gate's one-way probe reports `oneway=yes`. On a converted file such a build meets a position or `since` below
`import_end` first and refuses the OPEN as `CORRUPT` (`EVHOST_CORRUPT`); the probe then reports `oneway=unknown`
(`live_not_started`), which the gate also refuses. That is on purpose and stays so after the catch-up: such a build's
replay (`clubd status`) cannot follow the rewound position and would fail on the file.

Replay. At an OPEN whose route table has an open marker into B and whose stored position for B is behind the model's,
the model takes the stored position (the rewind), then checks each RECEIVED in B against the routing above. The check
that the stored position did not jump over a routed record is not made for that OPEN.

Cost. One extra pass over the file for B from 64, delivering only the history records; every record before the
gate that no route takes is read and skipped once. A routed record costs one scan of the route table for the gate.
Capacity: one marker row per flagged route, for good; a table already at 512 rows is `EVLINK_BACKFILL`.

## The saved state

`evlink_save(links, bytes, cap)` writes the folded state of the links into `bytes` (at most `EVLINK_SAVED_MOST`,
`33,352` bytes) in a fixed little-endian form with version `EVLINK_SAVED_VERSION` (`2`) and no pointers. It returns
`0` and writes nothing for a `NULL` pointer, an uninitialized value, replay mode, a `cap` too small, or a value on
which `evlink_begin` has begun placing (`begun`). `evlink_load(links, bytes, count)` takes a value made by
`evlink_init`, discards any earlier state, and checks the saved bytes: `EVLINK_OK` matches a fold up to the save
point (continue with `evlink_apply`, then `evlink_begin`); `EVLINK_SYSTEMS` (other count, names, own routes or
`build_routes`), `EVLINK_CATALOG` (other catalog count, scopes, lengths or heads), `EVLINK_CORRUPT` (other version
or broken bytes), `EVLINK_ARG` (`NULL`, replay mode or uninitialized value). After `EVLINK_SYSTEMS`, `EVLINK_CATALOG` or
`EVLINK_CORRUPT` the value is fresh; fold in full.

Loading is stricter than an OPEN: an OPEN may list a shorter catalog than the build has, while a saved state
requires equal system count, names, scopes, lengths, heads and own routes because ahead rows and carried routes
were judged against the saving build's catalogs. `evlink` does not store or compare `retired` directly (the key of the
program in `evsaved` does), though adding a carried route to `retired` causes `evlink_route_keep` to drop it, so
`evlink_load` returns `EVLINK_CORRUPT`.

`evlink_load` does not find every changed byte: it refuses only what no state can hold. Changes that describe another
possible state pass, for example nonzero `unsafe`, `import_state` `1` with zero `import_end`, a valid
`last_step_group` with `stepped_since_open` `0`, `UINT64_MAX` in an own route's `since`, another number of starts, a
target's place inside a record or behind the end of the file, or another outlet kind. So the caller must check the
CRC of the saved bytes (`evsaved` does), and that the event file holds the group of the save point, before it calls
`evlink_load`.

A value that has begun cannot be saved. A running host keeps a second value: a copy (struct assignment) taken
directly before `evlink_begin`. It gives this copy every record it has stored, its own OPEN first, with
`evlink_apply`. That reads no file and uses no window. The copy is always the fold of the file, and it can be saved
between any two groups.

| Piece | Bytes | Content |
|---|---|---|
| Head | 64 | 0 version u16 = 2; 2 zero u16; 4 program systems `n`; 6 `build_routes`; 8 `route_count`; 10 `ahead_count`; 12 `listed`; 14 `unsafe`; 16 `import_state`; 18 `stepped_since_open` 0 or 1 (all u16); 20 zeros (12); 32 `starts`; 40 `import_end`; 48 `opened_at`; 56 `last_step_group` (u64) |
| Program system | 56 + 40c | name 48 (zero-padded), catalog count `c` u16, zeros (6), each catalog as `evlink_put_catalog` writes it |
| Future system | 64 + 40c + round8(2o) | `future.records`, `future.bytes` raw bytes (`listed - n` entries, none when `listed <= n`) |
| Listed target | 16 | `targets[i].next`, `targets[i].listed_at` |
| Outlets | round8(2 + 2o) each | for each program system, `latest` then `prior`: count u16, kinds u16, zeros |
| Ahead row | 40 | `system` u16, `scope` u16, `count` u32, `head` 32 (strictly rising by `system * 16 + scope`) |
| Route | 16 | as in an OPEN (`evlink_put_route`); `since` is `UINT64_MAX` for an unlisted own route |
| Noted end | 8 | `noted_end`: the end of the last record of the fold, 0 or a place not before `opened_at` |
| Note | 16 | for each listed target `first`, `last`: both 0, or `64 <= first <= last < noted_end` in steps of 8; both 0 for a future system |

| Field of `evlink` | Status |
|---|---|
| `args` | not saved; caller's addresses |
| `starts`, `import_end`, `opened_at`, `last_step_group`, `import_state`, `stepped_since_open`, `listed`, `unsafe` | saved in the head |
| `opened` | made again from `starts > 0` |
| `route_count`, `routes` | saved; `known` from `since != UINT64_MAX` (or `index >= build_routes`), `carried` for `index >= build_routes` |
| `targets`: `next`, `listed_at` | saved; `known` from `index < listed` |
| `noted_end`, `targets`: `first`, `last` | saved behind the routes |
| `targets`: `seek` | made by `evlink_begin` |
| `takers`, `takers_after` | made by `evlink_init` from the routes of the build |
| `targets`: `cursor`, `record`, `kind`, `ready` | not saved; first `evlink_peek` makes them from `next` |
| `latest`, `prior` | saved |
| `future`, `ahead`, `ahead_count` | saved; `future.count` from `listed`, `future.bytes` by reading |
| `build_routes` | from the program; compared |
| `dropped_offset`, `dropped_route`, `dropped`, `begun`, `dropped_reserved` | results of `evlink_begin`; not saved, zero |

## What the fold notes for the search

An OPEN copies the position of a system that receives nothing. So the position of a quiet system stays far behind the end of the file, and
a search from there reads the whole rest again at every start. The fold has seen every one of these records already. In live mode it
keeps for each target `first` and `last`: every record up to `noted_end` that concerns the target at or after its position lies between them.
`evlink_begin` makes `seek` of it, and the search begins at the later one of `next` and `seek`. Once `next` is behind `last`, it goes on at `noted_end`:

| Note | `seek` |
|---|---|
| `last` below `next` | `noted_end`: nothing waits in what was folded |
| otherwise | `first` |

- The note only says where to look. `evlink_routed` decides about each record as before, so a note that is too wide costs reading and nothing else.
- The note is widened to everything folded so far (`evlink_note_unread`) where the fold could not judge a record with the routes that count at
  the end: a target the file did not list before; an OPEN with a position below the known one; a route whose `since` moved back; an open
  history marker; a new target; a route history that starts.
- Two things in the file are not touched: the bytes of an OPEN, and the position it stores.
- The routes of the build that take one kind of one system hang together in `takers` (256 rows by system and kind) and `takers_after`, so an event costs
  a look at the few routes of its row, not at all of them.
- Replay mode keeps no note. The search for removed routes in `evlink_begin` reads from the stored positions as before.

`evlink_peek_within(links, target, allowance, delivery)` is `evlink_peek` with an end: each record that was read and does not concern the target takes
`record_cost + size * byte_cost` from `allowance->left`. At 0 the answer is `EVLINK_LATER`; `next` stands behind the last record read and the next call
goes on there. Every call reads at least one record. Nothing may be written for any target before every search has ended with
`EVLINK_OK` or `EVLINK_END`, or the order of the steps could change; the host keeps to that.

## Raising the route limit

`EV_MAX_ROUTES` is the number of route rows: this build's routes, one marker row per flagged route, and the rows carried
from a newer file. A row is 24 bytes in each `evlink` value (one in a host, one in a replay) and 16 bytes in every OPEN.
The limit itself is not stored, and an OPEN of the same rows has the same bytes under any limit. The row count is
stored, and a reader refuses a count above its own limit as `CORRUPT`: the host does not start and leaves the file as it is.

1. Raise `EV_MAX_ROUTES` in a change of its own that adds no route. `src/evlink_body.c` does not compile when the largest
   OPEN body (every system row at its largest, every route row used) would pass `RAWFILE_MAX_BODY_BYTES`: 831 rows fit today.
2. Deploy it. The build with the higher limit must be live before the first build that uses it.
3. Only then add routes past the old limit. From the first OPEN with more rows on, no build with the lower limit opens
   the file, so a rollback ends at the build of step 2.

`club_route_rows_test` (`apps/club/app`) fails when fewer than 32 rows stay free and names these steps.

## A removed route with undelivered records (`EVLINK_DROPPED`)

A route the last OPEN listed and this build lacks is judged by the forward-reading rules first (below): only a route
this build declares retired comes to this search; any other route between a kind and a system the build knows is
`EVLINK_UNSAFE`. A retired route (no route of this build has its `from`, `from_kind`, `into` and `into_kind`, and the
build's `retired` list has that tuple) would, once the build drops it, leave the records of its `from_kind` that its target had not taken
unrouted: the target's position passes over them and nothing reports it. `evlink_begin` in live mode therefore
looks first, before it places any route or target. For each such route, in the order the last OPEN lists them, it
reads the file from the larger of the route's `since` and its target's position (the position already moved past the
origin of every later RECEIVED) up to the synced end (while the target has an open history marker: from the gate on
for any other route, whose records below the gate the target took before the rewind; for the route of that marker,
from the position, skipping its records in `[since, gate)`), and looks for an EVENT of the route's `from_kind` in the
route's source system. If there is one, `evlink_begin` returns `EVLINK_DROPPED` and changes nothing else: `starts`,
routes and targets stay as recovery left them, so a second call answers the same. `evlink_dropped_at(links, &route,
&offset)` then gives the route's index in the last OPEN (0-based, in the order of the stored table) and the offset of
the first such record; it is false after any `evlink_begin` that found nothing (and stays true after a drop until the next `evlink_begin`), for NULL pointers, and before the
first `evlink_begin`.

- The rule judges each removed route alone: a new route of the same kinds into another target starts at the end of
  the file, so it never carries the old records; the removed route's undelivered records still count.
- A record before the larger of `since` and the position does not count (the route never carried it, or its target
  took it). A record in a torn or unsynced tail does not count, because the read stops at the synced end.
- Cost: one read of the file from the start point to the synced end per removed route, through the windows of `evlink`
  (the OPEN record is read through the window of system 0, the search through the window of the route's target, or of
  its source when the target is system 0); at most 512 routes. Every value taken from the stored table is checked
  against the build's system count before it indexes anything; a read failure is `EVLINK_IO` or `EVLINK_CORRUPT`.
- An OPEN that lies at or past the synced end (a caller applied a record that the file does not hold) has no
  records after it to lose, so the search is skipped.
- The result lives in the handle's own fields `dropped_offset`, `dropped_route` and `dropped`, cleared at the start of
  every `evlink_begin`; `evlink_dropped_at` answers from them until the next `evlink_begin`, whatever is peeked,
  taken or read in between. The search clobbers the windows, so `evlink_begin` also forgets every cursor cache.
- Replay mode is unchanged: `evlink_begin` is `EVLINK_ARG`, and the model routes of `evlink_apply` still come from
  the stored OPEN records, so `evreplay` agrees with the file as before.

What the operator does when the host refuses with `EVLINK_DROPPED` (`EVHOST_LINKS`, the file untouched): bring the
route back in the build, so the records are delivered, or deliver and remove in two builds: run a build that still
has the route until the target has taken everything the route carries (`evlink_pending` 0), then the build without it.

## Forward reading: an older build opens a newer file (F500, ruling CX)

A build that adds a catalog entry, a subsystem or a system writes an OPEN the build before it does not know. Recovery
mode reads such a file instead of refusing it, so a deploy can be rolled back. Replay mode stays strict: `evreplay`
of a newer file with an older build is `SYSTEMS` or `CATALOG`, as before. With `fold_only`, `evreplay` runs `evlink` in
recovery mode and skips the newer records as the host does.

- FR1, systems past the build's count: framing only (name zero-terminated in 48 bytes, catalogs framed as below,
  outlets in bounds). The raw system record is kept (at most `EVLINK_FUTURE_BYTES`, 19,456: 16 systems of the
  largest size fit) and written back in this build's OPEN unchanged, except its link position, which follows the
  RECEIVED records of that system (`evlink_is_future`, `evlink_future_systems`).
- FR2, ahead catalogs: a listed catalog this build lacks, or one listing more entries than this build's, is kept as
  an ahead row (system, scope, count, head; at most `EVLINK_AHEAD_MAX`, 64; one more is `CATALOG`) and written back
  in place of this build's catalog of that scope, so the newer build finds its own head again
  (`evlink_ahead_covers`, `evlink_ahead_catalogs`). Framing still holds: scopes strictly rising and below 16, padding
  zero (`CORRUPT`), at most `EV_MAX_ENTRIES` entries (`CATALOG`). A catalog not longer than the build's keeps the
  exact head check, so a changed entry is still `CATALOG`. A catalog changed and grown in the same step cannot be told
  from a grown one by the shorter build; that case is the newer build's lock lint, not this check.
- FR3, routes the build lacks, judged when the OPEN is adopted:
  - a route this build has (same tuple), or one this build declares retired: as before (retired: the search above);
  - a route from a newer kind (a future system, or a kind past the build's catalog) or into a future system: carried,
    written back unchanged, never delivered by this build (`carried` in the route row); when this build's routes and
    the carried ones together pass `EV_MAX_ROUTES` (512), the open is `EVLINK_ROUTES_FULL` (`EVHOST_LINKS`), and
    nothing changes;
  - any other route, between a kind and a system this build knows: `EVLINK_UNSAFE` from `evlink_begin`, before the
    dropped-route search, and nothing changes. A build removes a route only by listing it in `retired`
    (`ev_application.retired`, append-only, covered by the lock lint), so a route that is just missing is an error,
    not a removal.
- FR4 (in `evhost`): records of a future system, and records of a known system whose kind an ahead row covers, are
  checked for framing and sequence and then skipped, never folded or run.
- FR5: this build's OPEN writes every future system's raw record, every ahead row (in place of this build's catalog
  of that scope) and every carried route after its own routes, so the file's declarations never shrink and the newer
  build that comes back finds its systems, catalogs and routes again (byte-compared by
  `an_older_build_carries_the_newer_declarations_forward`, for an older build that delivered nothing). It is not a
  copy of the newer OPEN: the known systems are this build's, with the target positions this build reached, so the
  newer build goes on delivering from there; a route both builds have keeps its stored `since`.
- FR6: the start line and `evhost_rc` gain no value; a host that skipped records says so in one more line.

A pending record of a newer route into a known system (a newer kind routed into a system the older build has) is not
delivered by the older build: the search above finds it and `evlink_begin` is `EVLINK_DROPPED`, so the older build
refuses (the deploy gate's oneway probe reads that as one-way). Removing the last system of an application looks
like a newer file to the build without it, so it is carried: the build opens whether or not records are pending into
that system, and they wait for the build that has it (`evhost_removed_test`,
`dropping_the_last_system_keeps_its_pending_record`). F501's CI check catches the removal before merge.

Outlets are redelivered only by the build that wrote them. When a newer build crashed inside a step group, the older
build that opens the file next does not redeliver that group's outlet records of a newer kind or system: it does not
know them as outlets (`evhost_is_outlet` answers from its own plan). The newer build, when it comes back, does not
redeliver them either, because redelivery reads only the file's last step group (`evhost_redeliver`), and that is
then the older build's. Such an outlet record is delivered at most once
(`evhost_forward_test`, `a_newer_outlet_lost_in_a_crash_is_not_sent_after_a_rollback`; its own build alone sends it
again, `a_newer_outlet_lost_in_a_crash_is_sent_again_by_its_own_build`). The record stays in the file.

## Delivery of one routed record, step by step

1. System A commits a group holding EVENT `e` (kind `k`, offset `p`). The synced end moves past it.
2. The host calls `evlink_peek(links, B)`. The cursor of B, started lazily at B's position in B's window, reads the
   committed records from its position; each record not routed into B moves the position past it.
3. `e` is routed into B when it is an EVENT of a system other than B, and either it is `rt.step_refused` whose
   payload's `origin_system` is B's number, or a route A → B with from kind `k` has `since <= p` (while B has an open
   history marker: also `p` at or past its gate, or `64 <= p < since` for a route with an open marker). Its kind for B is
   `rt.step_refused` or the route's `into_kind`. `peek` returns it, holds it, and sets the position to `p`.
4. `evstep_run` writes a RECEIVED record in B: origin (A's number, `e.seq`, `p`), `len`, `time_us` and payload of
   `e`, kind the mapped kind. The host calls `evlink_take`: B's position moves to `p + 48 + round8(len)`.
5. The group holding the RECEIVED commits (two syncs). Recovery later reads that RECEIVED and moves B's position to
   at least the end of `e`; the next OPEN stores that position.

## The model cursor (replay mode)

Replay keeps its own position per target, starting at the first OPEN that lists the target, and its routes from the
OPEN in force. For each RECEIVED in B, `evlink_apply` requires all of:

- B is listed by an OPEN so far, and some record is routed into B at or after the model position (`MISMATCH`);
- that record's system, `seq` and offset equal the RECEIVED origin's (a duplicate or a skipped record fails here);
- the RECEIVED kind is the mapped kind; `len`, `time_us` and every payload byte equal the origin's;
- the origin record ends at or before the RECEIVED record's group, so it was committed earlier.

Then the model takes the record. At an OPEN, step 5 above checks that the stored position did not jump over a routed
record; a stored position behind the model is accepted and the model keeps its own, except for a target that a
open history marker in that OPEN: there the model takes the stored position. `evlink_pending` counts what is
routed and not yet delivered.

## Why delivery is exactly once across a crash

A RECEIVED is written only inside a committed group, and B's position at open is the last OPEN's stored position
moved past the origin of every later RECEIVED in B. Each crash point:

| Crash | What the file holds | Next open |
|---|---|---|
| after `peek`, before the group with the RECEIVED is synced | the group's bytes, if any, have no COMMIT: `rawfile` cuts them | position from the last OPEN and earlier RECEIVEDs, still before `e`: `e` is delivered once, later |
| after the records' sync, before the COMMIT | same: no COMMIT frame, torn tail cut | same |
| after the COMMIT is synced | the RECEIVED is committed | recovery moves the position past `e`: never delivered again |
| while the OPEN group is written | torn OPEN cut, or the OPEN committed with the positions recovery computed | the same positions either way; an OPEN never moves a position past an undelivered record (the model checks it) |
| inside the imported range | links never start before `import_end`; only route history reads it | nothing of the range is delivered or redelivered, but once to a route listed after the import that starts history |

Order is file order: a cursor only moves forward and each RECEIVED must be the model's next routed record.
`evlink_crash_test` runs a 14-delivery scenario of three systems, kills the file system at every one of its steps,
revives, reopens, drains, and checks with a second, independent oracle over the records that every routed record has
exactly one RECEIVED, and that replay is clean with nothing pending.

## Choices where the contract is silent

- `evlink_init` also refuses a `window_bytes` that is not a multiple of 8, so each target's window stays 8-aligned.
- Catalog heads (`evcat_head`, a SHA-256 chain over every entry's canonical lines) are the same for the life of a
  build, yet a start checks one per catalog of every earlier OPEN and writes one per catalog in its own. The caller may
  pass a table of `head_cap` rows (`evlink_args.head_rows`, `evlink_head`): a head is looked up by catalog, entries
  array and length, computed on a miss and written to the first free row; a full table, or none (`NULL`, the default),
  computes every time. The table is the caller's and outlives the `evlink` value, so a process hashes each catalog
  once (`evlink_heads_test`, `a_head_table_keeps_the_body_and_fills_one_row_a_catalog`).
- A stored position or `since` must be 8-aligned and in `[max(64, import_end), OPEN group]`, or in `[64, import_end)`
  for a target with a marker row in the same OPEN (a position: an open marker); outside is `CORRUPT`.
- An OPEN listing fewer systems than an earlier OPEN is `SYSTEMS` (systems only grow).
- A record body cannot both list a system this build has under another name and be newer: the name check runs first.
- The start number must be exactly the previous one plus 1 (`CORRUPT`).
- Recovery: a RECEIVED whose origin lies before `max(64, import_end)` (64 for a target with a marker row) or ends after the record's group is `CORRUPT`;
  a RECEIVED of a system outside the build is `SYSTEMS`.
- Records inside the imported range are not looked at: no position moves and no step group.
- `evlink_prior_outlet` is false when no OPEN came before the last step group; `rt.step_refused` is true otherwise.
- `evlink_peek` before the target is placed, or for a target outside the build, is `EVLINK_ARG`.
- `evlink_pending` stops counting at a cursor error and keeps the position it had.

## Tests

`evlink_body_test` (sizes 16, 416 / 432, 21,904, byte pins, 256 routes byte for byte as
the build with the limit of 256 wrote them in `tests/data/open_256_routes_before.raw`, round trip), `evlink_identity_test` (section 8.5 and
every OPEN refusal), `evlink_begin_test` (route and target placement, backfill, `init`), `evlink_history_test`
(route history: every record once after the route delivered live records, refusals not taken twice, a crash in the
catch-up, a build without the flag, the done mark, a later flag, a second history beside a closed one, a fold by
newest origin time ending in the latest state; the imported range once through a crash, a rollback and a roll
forward, a plain route never below the import end, an imported time-0 fact losing to a later live one, a done mark
over plain records then replay, a plain route retired in the catch-up dropping nothing, the history route retired in
the catch-up being dropped, a route listed again leaving its closed marker shut, a new target taking the imported
range once, a marker in the last route row and one past it),
`evlink_gate_test` (a target that took nothing takes the history once, across restarts and with records waiting; two files
the build before wrote, `tests/data/shut_before.raw` and `history_before.raw`, are continued byte for byte), `evlink_import_test`
(marks, order, `import_end`), `evlink_outlets_test` (prior outlets, last step group), `evlink_cursor_test` (peek,
take, many-to-one, two routes out, refusals routed back, pending), `evlink_model_test` (duplicate, skip, changed
byte, kind, time, length, origin, stored positions), `evlink_crash_test` (exactly once at every crash step, new
route, backfill into a new system, imported range, unfinished import), `evlink_dropped_test` (the removed-route
search: nothing pending, one pending record with route and offset and the file unchanged, records before the position,
a new route beside a removed one, a gone system, replay mode, several removed routes, a record exactly at `since` and
at the target's position, before `since`, in the last group, in a torn tail, of another system, 512 routes; every
removal is declared retired), `evlink_forward_test` (the older build opens a newer file, carries its declarations,
the newer build returns and delivers the backlog, `UNSAFE` for a known-kind route and an undeclared removal, declared
removal with and without pending records and with a rollback, a head change within the build, a renamed system,
strict replay, future-system framing, identical bytes for the same build). Fuzz targets: `evlink_open_fuzz` (OPEN and
IMPORT bodies, random and mutated, both modes, round trip of accepted bodies; `EVLINK_DROPPED` from `evlink_begin` is a defined outcome there, though the
fuzzed OPEN is never in the file, so the search is skipped) and `evlink_model_fuzz` (random
host runs with at most one injected delivery fault; replay must report it, and only it), `evlink_forward_fuzz` (random
runs switching between an older and a newer build, after which the newer build delivers everything and replay agrees;
and newer OPEN bodies, mutated, applied by the older build, whose own OPEN must round trip byte for byte and, when
unmutated, keep every byte but the start number and open in the newer build; the run fails when the first 1,000 bodies
reach no round trip). `evlink_forward_body_test`
runs the same body checks (`tests/forward_body.*`) on fixed inputs: unmutated, another start number, in the file.
`evlink_saved_test` (quad file across all 16 borders comparing folded and loaded values, running host copy, future
systems and ahead catalogs, unsafe route, import marks), `evlink_saved_form_test` (sizes, pinned first and last
bytes, refusal of other programs and broken forms, allowed states, refused saves and loads) and `evlink_load_fuzz`
(arbitrary and mutated saved bytes, round trip of accepted states, fixed case with a target placed inside the first
OPEN). `evlink_note_test` (a start reads the same few records of a short and of a long file, a record far back is
found at once, a taken one is not looked for, a saved state keeps the note, a search goes on where it stopped) and
`evlink_note_play_test` (120 random files with several builds, refusals, partial deliveries and a crash at a random step). Besides,
`tests/link_kit.c` compares after every start of every test here, the fuzz targets included, all that waits for each target:
found with the note and in pieces, and found by a full search from the stored position.
