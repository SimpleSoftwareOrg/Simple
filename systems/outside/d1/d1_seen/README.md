# outside.d1 seen

What Outside last put to Venue for each website event, series, reservation and the content of each event, so the d1 parser (`d1.parse`) can leave
out a row that has not changed since the last pull. Only the row's puts are left out (`calendar.put_event`, `put_name`,
`put_slug`, `put_event_series` for an event; `calendar.put_series` for a series; `reservations.put` and `put_cancelled`
for a reservation; `calendar.put_content`, `put_tickets` and `put_images`, each for itself, for the content of an
event). The sweep-end gap, results and the walk records are emitted as before.

| Part | Content |
|---|---|
| module | `d1.seen`; descriptor `d1_seen_module`; C prefix `d1_seen`; one instance, last in the `d1` subsystem |
| selector | `d1.seen` (`d1_seen_rows`, 149,624 bytes): up to 768 rows of `{family, id, digest, time of the last put}` sorted by family then id, per family the time the last full listing finished, its `full` flag and the `go` of its current page, the `overflow` flag and the `readers` number; up to 2,048 reservations of `{id, digest of the last put, digest of Venue's last set, cancel time, time of the last put}` sorted by id; up to 512 events of `{id, digest of the last texts, tickets and images}` in no order |
| handlers | none; `d1.parse` reads `d1.seen` and `outside.venue` and asks `d1_seen_same`, `d1_seen_booking_same`, `d1_seen_content_same` and `d1_seen_copies` |
| folds | `outcall.go`, `outcall.result`, the five calendar puts and the two gaps above, `reservations.put`, `put_cancelled`, `drop`, `set` and `removed`, the three content puts, `calendar.event_removed`, `d1.pull_again`, `rt.started` (it changes nothing; kept so the plan is unchanged) |
| slot | `sync.run_wanted` (fold only) |

The module is pure and changes state only in the folds of records (AE1).

## The rules

- Families: events (`D1_OP_EVENTS`), series (`D1_OP_SERIES`) and the hourly listing of all reservations
  (`D1_OP_RESV_ALL`), and the stream of changed reservations. Checks and pushes are never left out; their puts are
  noted.
- **The stream of changed reservations** (`D1_OP_RESV_CHANGED` from a cursor) reads from two minutes before its cursor,
  so each read returns the last changed row again. A row of it is left out only while Venue holds it as put
  (`d1_seen_booking_streamed`), with no hour of grace, so a refused row is put at every read. While a full listing is
  owed (none has ended yet, a requested sync, new readers, a full listing that failed, `d1.pull_again`) every row of it
  is put.
- **The read after a start.** The cursor of the changed stream is not kept, so the first pull after a start reads the
  whole table (`D1_OP_RESV_CHANGED`, page 0, cursor 0; `whole_table` marks it until the next page 0). It counts as a
  listing of all reservations: the same full listings every six hours, the same end. A row of it is left out only while
  Venue holds it as put (`d1_seen_booking_streamed`); the hour of grace for a row put lately does not apply, so a refused
  text is put at every start. What changed on the website while the service was stopped differs from the last put and is
  put. A requested sync between two of its pages ends the mark: the rest is put and the next listing is full.
- **A reservation** is left out only when the digest of its put (with its texts) and its cancel time equal the seen ones,
  the listing is not full, Outside's copy of Venue holds the same event, table, times, party, status, language and text
  marks, and Venue's last `reservations.set` of it, before or after the put, says the same with every text (`held`).
  Vanished reservations are found by `D1_OP_RESV_MISSING`, not by gaps, so there is no gap rule.
- **A reservation or text Venue refused** is not held: Venue writes a refused text with length 0 in its
  `reservations.set`, and no `set` at all for a refused row. Such a row is put again at every hourly listing, as every
  row was before, until a `set` carries all of it. When Venue later takes only the text it says so in
  `reservations.text_set`, which is not routed here, so the row is still put hourly until its next change.
- **The content of an event** (`D1_OP_EVENT_CONTENT`, every ten minutes) is three records: all texts in one, all tickets
  in one, all images in one. Each is left out while its digest equals the one of its last put and the listing is not
  full, so one changed text puts the texts of that event and no ticket. A text changed away and back is put both times.
  An event that ends or leaves the list keeps its row, as Venue keeps its content. When Venue removes the event it
  clears the content too, so `calendar.event_removed` forgets the row and makes the next listing full: a place in Venue
  is free then, and what Venue refused for want of room (`FULL`, 512 events, as many as its calendar) gets in.
- **Content Venue refused** cannot be told here: Venue's content facts are not routed to Outside. It is put again at the
  next full listing, at most six hours later, and at once after a change, a requested sync or a removed event. An event
  past the 512th row is not noted and always put.
- An event or series is left out only when the digest of all its puts equals the seen one, neither a seen row nor an event or series
  Venue holds lies between the last issued id and the row's id, the family's listing is not full and the table has not
  overflowed, and Venue holds the row as it was put.
- **A row Venue refused** is not taken as seen. Venue's refusal is not routed here (a known kind newly routed into a
  known system cannot be rolled back), but `outside.venue` holds everything an event or series is put with (times,
  brands, status, name, slug, series), so the digest of what Venue holds is compared with the digest of the puts. If they
  differ the row is put again, at most once an hour (`D1_SEEN_AGAIN_S`) counted from its last put.
- A start keeps every row, the times of the last full listings and the overflow flag: the table is the fold of the
  puts the file holds, so a restart with the same rows emits none of them.
- **New readers.** A target that a new build newly routes the puts to starts at the end of the file, so it has to be
  given every row once. The parser writes `D1_SEEN_READERS` into the result of each page of a listing
  (`d1_done_page.readers`); when it is not the number seen before, the next listing of each family is full, unless this
  page opened a full one. **Raise the number in the pull request that routes one of the puts to another system**:
  `apps/club/app/tests/club_readers_test.c` pins the number and the systems together. An older build wrote 0. The read
  after a start carries no number and comes before the first page that does, so a new reader gets the reservations at the
  listing after it, at most an hour later.
- A full listing: the first of its family after a `pull_again`, a requested sync (`sync.run_wanted` for the website), an
  overflow or a clock that went back, the first at least six hours (`D1_SEEN_FULL_EVERY_S`) after the last full one, and
  the first after a page of a full listing whose `outcall.result` was not OK. The fold of an `outcall.go` with page 0
  decides, by the record's time. A full listing counts as done, and its time is kept, only at its sweep-end gap (the gap
  reaching the highest id, which the last page of a listing emits once it is OK), or for reservations and content at the
  result of a page with fewer than 25 or 5 rows (a first page with no row at all does not count); a listing cut by a start between pages has neither, so the next listing is full again. A listing that never reaches its sweep end (the page cap, rows
  out of order) leaves every later listing full: more puts, never fewer.
- The gap folds mirror Venue's rule (`cal_gap.c`): a `drop_event_gap` or `drop_series_gap` drops at most 8 seen rows
  of its family inside it, lowest first, with the same bounds flags. The 8 is `CALENDAR_GAP_REMOVES_MAX` of the
  calendar catalog, which Venue's `CAL_REMOVES_MAX` is.
- The parser repeats a gap whose span holds `m` events or series Venue still holds `ceil(m / 8)` times, at most 8
  (`D1_SEEN_COPIES_MAX`), and only from the emit room the slice's quiet rows freed, so a slice never emits more
  records than it does today. A wider gap clears over the next pulls, since such a row is never left out.
- The digest is FNV-1a 64 over each put record followed by its text tail, in emit order; a change of any single
  byte changes it.
- A full table sets `overflow`; rows it could not hold are never left out (they are not found), and the next listing
  of events or series is full and clears it. Venue holds at most 512 events and 64 series, so 768 rows do not overflow in
  use. A reservation past the 2,048th (Venue holds no more either) is not noted and always put.

## Files

| File | Content |
|---|---|
| `d1_seen.h` | the state, the constants, `d1_seen_view` (the seen rows and `outside.venue`) and the queries the parser uses |
| `src/d1_seen_glue.c`, `.h` | the fixed-shape glue |
| `src/d1_seen_table.c` | the digest, the family of an operation and the sorted table lookups |
| `src/d1_seen_fold.c`, `src/d1_seen_rows.c` | the folds |
| `src/d1_seen_venue.c` | what Venue holds and its digest, by `outside.venue` |
| `src/d1_seen_bookings.c` | the table of reservations, its folds and `d1_seen_booking_same` |
| `src/d1_seen_contents.c` | the table of event content, its folds and `d1_seen_content_same` |
| `src/d1_seen_judge.c` | `d1_seen_same` and `d1_seen_copies` |
| `tests/` | the folds, the gap rule, the full listings, the Venue mirror, the copies and the digest |
