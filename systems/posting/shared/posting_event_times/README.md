# posting_event_times

A table that remembers, per calendar event, the origin time of the newest fact of each kind. `editorial.drafting`,
`editorial.posts` and `posting.content` each hold one in their state, so facts may arrive in any order.

Why it exists: the seven calendar routes from Venue into posting carry route history (`lib/rt/evlink/README.md`).
Old facts arrive after newer ones, each with the `time_us` of its first record.

## Rules

- Kinds: core (`event_set`), name, slug, content, tickets, images, and the removal.
- `posting_event_times_take` returns true only when the fact is the newest known of its kind. A tie goes to the later
  delivery. An imported fact has time 0 and is the oldest.
- A removal is remembered with its time. It clears every kind that is not newer than it, and older facts stay out. A fact
  of the same time or newer brings the event back.
- "Newest time seen" is the largest record time given to `posting_event_times_see` or `take`, except for a leap (below). It
  only moves forward and never comes from a clock or from a payload. A fact older than it is "late".
- `posting_event_times_end` gives the end of an event whose core fact is held.
- An event has ended when its end is before the newest time seen, in whole seconds, or when it is removed.
- `posting_event_times_phase` says unknown (no core fact), upcoming or ended.

## A full table

512 rows hold every kind of an event; the calendar itself holds at most 512 events. 1,024 smaller entries, called
"gone", hold only the id and the deciding time (of the core fact or the removal) of an event that lost its row.

1. An upcoming event is never dropped for an ended one.
2. The ended or removed event with the earliest end loses its row first, ties by lowest id, and goes to "gone".
3. An arriving ended event that ends before all of these goes to "gone" at once.
4. An arriving upcoming event may also take the row of an event without a core fact.
5. Otherwise the fact is refused and `refused` counts it.

A "gone" event comes back only by a core fact or a removal that is not older than its deciding time. When "gone" is full,
its oldest time is dropped and becomes the floor: an event unknown to both tables is refused below the floor. So a
dropped event cannot come back through an older fact.

## One wrong time

The host stamps records with the wall clock as it is, so the log does not promise that a time is right. A time more than
366 days after the newest one is a leap. One leap is only remembered in `leap_us`. The newest time moves when a second,
different leap comes before any ordinary newer time, and then to the earlier of the two. So one wrong time changes
nothing, and after a silence of more than a year the second record sets the time right. The rule starts when the newest
time is itself more than 366 days after 1970.

What is left: a clock that is wrong by less than 366 days, or wrong for several records, does move the newest time. Then
events look ended too early. Nothing stops: rows and slots go to the events with the latest ends, and drafting takes its
"now" for the planning window from the next tick.

## Size

`posting_event_times` is 69,672 bytes: 512 rows of 88 bytes, 1,024 entries of 24 bytes, and 40 bytes of times and counters.

## Tests

- `posting_event_times_test` pins the size and each rule.
- `posting_event_times_full_test` pins a full table, 1,200 and 3,000 events in random order, the floor and a far time.
- `posting_event_times_fuzz` checks the table's invariants over random facts.
- `dates_kit` makes the history of 600 events, 25 upcoming, for `posts_dates_test` and `posting_content_dates_test`.
- `history_kit` makes random facts with random times and ties, and a plain newest-time model. The three modules above
  run it in `drafting_model_test`, `posts_history_test` and `posting_content_history_test`.
