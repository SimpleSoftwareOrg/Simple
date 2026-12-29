# post_nights

A pure library for the lists of up to 8 nights a post names, kept in a book of 32 rows.
It has no events, no clock of its own, no allocation and no writable static data.

- A row is free when `count` is 0; a free row is all zero bytes and two books that have
  taken the same calls are equal byte by byte.
- A row belongs to its post until the post is finished. `use` says how far the post is: `POST_NIGHTS_DRAFT`, `POST_NIGHTS_WAITS` (approved and
  not out), `POST_NIGHTS_ONLINE` or `POST_NIGHTS_STOPPED` (withdrawn, or rejected and not online). A row that waits is never given away.
  Room here is not all a new list needs: `week_watch` also counts each post it still watches, an online one too.
- `post_nights_set` replaces the whole list of one post in its row and keeps its `use`. `count` 0 frees the row
  and answers true, also when there was no row. A new post takes the first free row, then the first row whose nights are all over and that does not
  wait, then the first row of a stopped post, then the first row of one that is online, and starts as a draft. A full book, a count above 8, a zero post id,
  a zero event id or a repeated event id answers false and leaves the book unchanged. The
  unused places of a row are zero.
- `post_nights_find` returns the row of a post or NULL and never a free row, not even for
  the zero id.
- `post_nights_has_room` answers what `post_nights_set` with a right list of count 1 would
  answer and changes nothing.
- `post_nights_gives_way` is the row that a new post would take from another one, NULL when
  the post has a row, a free one is left or the book is full. The caller tells the other post
  that its list is gone (`POSTING_BOOK_NAMES_KEPT` and the two others in `posting_book`).
- `post_nights_note_use` writes the `use` of a row and does nothing for a post without one. The list of a finished post stays readable until
  another post needs the room.
- `post_nights_same` compares the kept ids of a post in order, ignoring `end_utc`; a post
  without a row equals a list with count 0.
- `post_nights_place` returns the index of an event in a row, `POST_NIGHTS_NONE` when it is
  absent or the row is NULL.
- `post_nights_is_over` is true when every end is before now, false when one is equal or
  later, and true for NULL.
- `post_nights_last_end` is the largest end of a row, 0 for NULL or an empty row.
- `post_nights_event_end` writes a new end into every row that names the event.
- Every pointer may be NULL and then the answer is false, NULL, `POST_NIGHTS_NONE`, 0 or
  nothing.

## Bounds

Every search is a linear scan of a fixed-size table and its work is bounded by constants.
Finding or placing a post scans at most 32 rows of 16-byte ids. Looking for a free row,
a row that is over, of a stopped post or of one online scans at most 32 rows each. `post_nights_event_end` scans 32 rows and at most 8 event
ids in each. `post_nights_place`, `post_nights_is_over`, `post_nights_last_end` and
`post_nights_same` scan at most 8 ids. List validation checks at most 8 ids against at most 7
earlier ids, 28 comparisons. No loop restarts a search from earlier input.

`tests/post_nights_fold_test.c` (suite `post_nights_fold`) checks `post_nights_take` and `post_nights_note_end`:
the ends come from the calendar, an empty list frees the row, a list over 8 changes nothing, a later end reaches
every row and an unknown event changes nothing. Its loops scan the fixed tables of at most 32 rows and 8 ids once.
