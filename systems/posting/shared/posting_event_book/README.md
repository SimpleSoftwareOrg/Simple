# posting_event_book

The rows of `posting_content` for one calendar event, and which row a new event gets. Plain values, no state and no events:
`posting_content` keeps the table, reads the calendar's facts and calls these functions.

- `posting_event_book_event`: one row, with its texts, tickets and pictures. `posting_content` names it `posting_content_event` and checks at
  build time that every size here is the calendar catalog's.
- `posting_event_book_find`, `posting_event_book_count`: the row of an id, else a number past the table; how many rows are used.
- `posting_event_book_place`: the row of a known event, else a free row, else the one that `posting_event_seats_free` gives up. An event that
  ended gets no free row from anything but its core fact. A refused event counts in `dropped`, unless it ended and its fact came late. Which
  events a post still names is worked out once for each such choice, in one walk over the posts.
- `posting_event_book_open`: the row now holds this event. A row of another event is cleared first.
- `posting_event_book_texts_fit`, `posting_event_book_put_texts`, `posting_event_book_put_tickets`, `posting_event_book_put_images`: one fact into
  the row. The caller has checked the counts.
- `posting_event_book_forget`: a removal clears every kind that is not newer than it; a row that holds nothing after that is free.
- `posting_event_book_subject`, `posting_event_book_has_event_of`: what a route is chosen by, and whether the post's event is known.

Which fact is the newest is decided by `../posting_event_times`, how the seven texts are cut by `../posting_event_texts`.
