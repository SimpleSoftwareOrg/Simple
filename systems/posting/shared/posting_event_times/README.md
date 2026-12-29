# posting_event_times

A table that remembers, per calendar event, the source number of the newest fact of each kind. `editorial.drafting`,
`editorial.posts` and `posting.content` each hold one in their state, so facts may arrive in any order.

Why it exists: the seven calendar routes from Venue into posting carry route history (`lib/rt/evlink/README.md`).
Old facts arrive after newer ones, each with the number and the `time_us` of its first record.

## Rules

- Kinds: core (`event_set`), name, slug, content, tickets, images, and the removal.
- The order is the source number: `source_seq`, the number the fact's first record has in its own log (`ev_source_seq`,
  `lib/rt/evcontract/evsource.h`). The higher number is the newer fact. A record's time never decides which fact holds; it
  only sets the "newest time seen" and what is "late".
- `posting_event_times_take` returns true only when the fact is the newest known of its kind. A tie goes to the later
  delivery. An imported fact may have no time (`INT64_MIN`); its number follows the order of the import like any other.
- A removal is remembered with its number. It clears every kind that is not newer than it, and older facts stay out. A fact
  of the same number or a higher one brings the event back.
- `highest_seq` is the highest number ever given to `take`, kept or not. 0 means that no calendar fact came yet.
- "Newest time seen" is the time of the last tick given to `posting_event_times_tick`, also an earlier one than before.
  Between two ticks `posting_event_times_see` and `take` move it forward. A leap is the exception (below). It never comes
  from a payload. A fact with an earlier time is "late". A tick with no time (`INT64_MIN` or 0) changes nothing.
- `posting_event_times_end` gives the end of an event whose core fact is held.
- An event has ended when its end is before the newest time seen, in whole seconds, or when it is removed.
- `posting_event_times_removed` says that the event was removed and is still remembered as such; an event whose row went to
  "gone" gives false, because "gone" does not know why.
- `posting_event_times_phase` says unknown (no core fact), upcoming or ended.

## A full table

512 rows hold every kind of an event; the calendar itself holds at most 512 events. 1,024 smaller entries, called
"gone", hold only the id and the deciding number (of the core fact or the removal) of an event that lost its row.

1. An upcoming event is never dropped for an ended one.
2. The ended or removed event with the earliest end loses its row first, ties by lowest id, and goes to "gone".
3. An arriving ended event that ends before all of these goes to "gone" at once.
4. An arriving upcoming event may also take the row of an event without a core fact.
5. Otherwise the fact is refused and `refused` counts it.

A "gone" event comes back only by a core fact or a removal that is not older than its deciding number. When "gone" is full,
its lowest number is dropped and becomes the floor: an event unknown to both tables is refused below the floor. So a
dropped event cannot come back through an older fact.

## Which event of a module gives up its place

A module that holds fewer events than this table has `POSTING_EVENT_SEATS` (128) places, four months with an event every night,
and asks `posting_event_seats_free`. It describes its places with
`posting_event_seats` (one function gives the id, the end, the arrival and "pinned", which is an event a post still needs). The answer
is a place, or `count` when the arriving fact has to stay out: an event that has ended goes first, an upcoming one never makes room
for an ended one, and only a fact that is not late may push out the event that arrived first and is not pinned.

## One wrong time

The host stamps records with the wall clock as it is, so the log does not promise that a time is right. A time more than
366 days after the newest one is a leap. One leap is only remembered in `leap_us`. The newest time moves when a second,
different leap comes before any ordinary newer time, and then to the earlier of the two. So one wrong time changes
nothing, and after a silence of more than a year the second record sets the time right. The rule starts when the newest
time is itself more than 366 days after 1970.

No wrong time changes a kept fact, a removal or the floor, for those go by number.

What is left: a wrong time less than 366 days ahead, or two leaps, do move the newest time until the next right tick.
Until then events look ended too early. A tick more than 366 days ahead needs a second one, as any leap does.

## Size

`posting_event_times` is 69,680 bytes: 512 rows of 88 bytes, 1,024 entries of 24 bytes, and 48 bytes of times, numbers and
counters.

## Tests

- `posting_event_times_test` pins the size and each rule, the tick's too.
- `posting_event_times_full_test` pins a full table, 1,200 and 3,000 events in random order, the floor and a far time.
- `posting_event_times_order_test` pins that the higher number wins with any pair of times, that any order of delivery keeps
  the same facts, and that far future times in a full "gone" table still let a new event in.
- `posting_event_times_fuzz` checks the table's invariants over random facts with wrong times.
- `dates_kit` makes the history of 600 events, 25 upcoming, for `posts_dates_test` and `posting_content_dates_test`.
- `order_kit` makes six short histories with wrong times, for `drafting_order_test`, `posts_order_test` and
  `posting_content_order_test`.
- `history_kit` makes random facts with random numbers, ties and wrong times, and a plain highest-number model. The three
  modules above run it in `drafting_model_test`, `posts_history_test` and `posting_content_history_test`.
