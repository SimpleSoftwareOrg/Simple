# pictures.nights

The calendar facts of a night that are printed on its picture, and what they were at the last two OKs. It only folds: no handler, no emit, no clock
of its own, no picture file.

| Selector | Bytes | Folds |
|---|---:|---|
| `pictures.nights` | 518,280 | `calendar.event_set`, `event_named`, `event_removed`, `event_series_set`, `event_content_set`, `event_images_set`, `sets.ok_given`, `clock.tick` |

| Part | Count | Bytes each | Bytes |
|---|---:|---:|---:|
| nights | 128 | 3,960 | 506,880 |
| lost ids | 512 | 20 | 10,240 |
| times and counts | 1 | 56 | 56 |
| scratch for the facts text, zero between folds | 1 | 1,104 | 1,104 |

With `sets.book` (663,072 bytes) the two states are 1,181,352 bytes.

A night holds its start and end, brand, extra brands, status, name (56 bytes), line-up (1,024 bytes), series id, up to 16 website pictures (size number
and SHA-256 of the address; a name that is no size of `sets_catalog` is skipped), its facts hash and two OK snapshots.

## Folding

- The order of the log decides. The last entry wins for a date, a name, a line-up, the pictures and a removal, whatever time it carries.
- A part that comes before `event_set` is kept for that id. `event_removed` frees the place; a later entry for the id starts anew.
- A name over 56 bytes or a line-up over 1,024 bytes leaves that part empty and counts in `unapplied`. So does every entry that is not valid: a zero id,
  an end not after the start, reserved bytes, a wrong tail, more than 16 pictures, a bad `sets.ok_given`.

## Now

"Now" is used only to choose who leaves a full table. It is the newest time of the entries and ticks, with one guard: a time more than 366 days after the
newest one is remembered only, and moves "now" when a second, different one comes before an ordinary newer time. So one wrong time changes nothing. A
clock wrong by less than 366 days, or wrong for several entries, does move "now"; so does a wrong first time. An unsynced time is ignored.

## Who leaves when the 128 places are full

"Over" means the end is not after now. "Bare" means a record without its `event_set`.

| Arrives | After a tick | Before the first tick |
|---|---|---|
| a night | the over night with the earliest end; else the oldest bare record; else not kept | oldest bare record; else the earliest end, if earlier |
| a part of an unknown event | the oldest bare record; else the over night with the earliest end | oldest bare record; else the earliest end |

- A past night that ends before every over one is not kept.
- Counts: `not_held`, a night that found no room and is upcoming; `parts_dropped`, a part that found none, or a bare record that left; `displaced`, a night that left while
  its end was after "now"; `came_back`, an id that returned after something of it was lost.
- Before the first tick nothing is known to be upcoming. The latest ends stay, so upcoming nights stay while there are at most 127 of them.

## Missing facts

The calendar does not send a name or line-up again when only the date changes. When a record leaves with a name, line-up, series, pictures or OK texts,
or such a part finds no room, the id is remembered with what was lost (the last 512 ids). If the id comes back, the night carries those bits.
`nights_missing(night)` gives them, and always the name bit for a night without a name; a part that arrives again clears its bit, a new snapshot the OK
bit. A person must see these nights. Past 512 lost ids, only the missing name shows.

## Facts hash and OK snapshots

`nights_facts` gives SHA-256 over `"NIGHT\x01"`, the start as i64 little-endian seconds, the name length as u16 and the name, the line-up length as u16
and the line-up. End, brand, status, series and pictures are not in it. A night without `event_set` has no facts.

When `sets.ok_given` names a night and its record carries the hash of the facts held at that moment, start, name and line-up are kept. The last two
different facts are kept. `nights_ok_of` finds them by the hash that `sets.book` holds. When they are not held, only "changed" can be said, not what.
The module does not look at who gave the OK: the module that writes the entry decides that.

## Reading

`nights_find` by id and `nights_next` (start in `[from, to)`, in order of start then id) give only nights with an `event_set`.

## Tests

`nights_folds_test`, `nights_log_test` (log order, wrong clocks, the running night, what came back), `nights_facts_test`, `nights_oks_test`, `nights_room_test` (each limit and one more), `nights_year_test` (312 nights a year, in history
order and in random order), `nights_wiring_test` (every kind through the engine and a refold), `nights_model_fuzz` (parts and removals against a plain model),
`nights_room_fuzz` (no upcoming night leaves), `nights_bytes_fuzz` (any bytes into every fold).
