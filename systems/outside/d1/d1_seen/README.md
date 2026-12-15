# outside.d1 seen

What Outside last put to Venue for each website event and series, so the d1 parser (`d1.parse`) can leave out a row
that has not changed since the last pull. Only the row's puts are left out (`calendar.put_event`, `put_name`,
`put_slug`, `put_event_series` for an event; `calendar.put_series` for a series). Reservations are never tracked or
left out: the hourly reconcile (`D1_OP_RESV_ALL`) re-puts every one, so Venue repairs a reservation whose text it
refused or that drifted. The sweep-end gap, results and the walk records are emitted as before.

| Part | Content |
|---|---|
| module | `d1.seen`; descriptor `d1_seen_module`; C prefix `d1_seen`; one instance, last in the `d1` subsystem |
| selector | `d1.seen` (`d1_seen_rows`, 24,632 bytes): up to 768 rows of `{family, id, digest}` sorted by family then id, per family the time the last full listing finished, its `full` flag and the `go` of its current page, and the `overflow` flag |
| handlers | none; `d1.parse` reads `d1.seen` and `outside.venue` and asks `d1_seen_same` and `d1_seen_copies` |
| folds | `outcall.go`, `outcall.result`, the five calendar puts and the two gaps above, `d1.pull_again`, `rt.started` (it changes nothing; kept so the plan is unchanged) |

The module is pure and changes state only in the folds of records (AE1).

## The rules

- Families: events (`D1_OP_EVENTS`) and series (`D1_OP_SERIES`). Reservation listings, checks and pushes are never
  left out.
- A row is left out only when the digest of all its puts equals the seen one, Venue holds it (in `outside.venue`:
  a used event, a series), neither a seen row nor an event or series Venue holds lies between the last issued id
  and the row's id, the family's listing is not full and the table has not overflowed. Anything else is emitted as
  before. An event or series Venue refused is therefore put again at the next pull; a refused change of a row Venue
  holds comes back at the next full listing.
- A start keeps every row, the times of the last full listings and the overflow flag: the table is the fold of the
  puts the file holds, so a restart with the same rows emits none of them. A target that a new build newly routes
  the puts to (as Trade was for iCash items) gets every row at the first full listing, at most an hour after the
  last one.
- A full listing: the first of its family after a `pull_again`, after an overflow, after a clock that
  went back, the first at least an hour after the last full one, and the first after a page of a full listing whose
  `outcall.result` was not OK. The fold of an `outcall.go` with page 0 decides, by the record's time. A full listing
  counts as done, and its time is kept, only at its sweep-end gap (the gap reaching the highest id, which the last
  page of a listing emits once it is OK); a listing cut by a start between pages has no sweep-end gap, so the next
  listing is full again. A listing that never reaches its sweep end (the page cap, rows out of order) leaves every
  later listing full: more puts, never fewer.
- The gap folds mirror Venue's rule (`cal_gap.c`): a `drop_event_gap` or `drop_series_gap` drops at most 8 seen rows
  of its family inside it, lowest first, with the same bounds flags. The 8 is `CALENDAR_GAP_REMOVES_MAX` of the
  calendar catalog, which Venue's `CAL_REMOVES_MAX` is.
- The parser repeats a gap whose span holds `m` events or series Venue still holds `ceil(m / 8)` times, at most 8
  (`D1_SEEN_COPIES_MAX`), and only from the emit room the slice's quiet rows freed, so a slice never emits more
  records than it does today. A wider gap clears over the next pulls, since such a row is never left out.
- The digest is FNV-1a 64 over each put record followed by its text tail, in emit order; a change of any single
  byte changes it.
- A full table sets `overflow`; rows it could not hold are never left out (they are not found), and the next listing
  is full and clears it. Venue holds at most 512 events and 64 series, so 768 rows do not overflow in use.

## Files

| File | Content |
|---|---|
| `d1_seen.h` | the state, the constants, `d1_seen_view` (the seen rows and `outside.venue`) and the queries the parser uses |
| `src/d1_seen_glue.c`, `.h` | the fixed-shape glue |
| `src/d1_seen_table.c` | the digest, the family of an operation and the sorted table lookups |
| `src/d1_seen_fold.c`, `src/d1_seen_rows.c` | the folds |
| `src/d1_seen_venue.c` | what Venue holds, by `outside.venue` |
| `src/d1_seen_judge.c` | `d1_seen_same` and `d1_seen_copies` |
| `tests/` | the folds, the gap rule, the full listings, the Venue mirror, the copies and the digest |
