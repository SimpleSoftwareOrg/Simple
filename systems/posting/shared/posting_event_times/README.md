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
- "Newest time seen" is the largest record time given to `posting_event_times_see` or `take`. It only moves forward and
  never comes from a clock or from a payload. A fact older than it is "late".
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

One record time far in the future makes every event look ended. Nothing stops: rows and slots then go to the events with
the latest ends, and drafting takes its "now" for the planning window from the next tick.

## Size

`posting_event_times` is 69,664 bytes: 512 rows of 88 bytes, 1,024 entries of 24 bytes, and 32 bytes of counters.

## Tests

- `posting_event_times_test` pins the size and each rule.
- `posting_event_times_full_test` pins a full table, 1,200 and 3,000 events in random order, the floor and a far time.
- `posting_event_times_fuzz` checks the table's invariants over random facts.
- `history_kit` makes random facts with random times and ties, and a plain newest-time model. The three modules above
  run it in `drafting_model_test`, `posts_history_test` and `posting_content_history_test`.
