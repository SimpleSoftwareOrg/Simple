# week_watch

A hand-written post names no event, so nothing about an event can end its approval. This library keeps, for each such
post, the public events its week held when its text was written, and says what differs now.

- The week is seven local days from the post's start.
- The mark is taken from a new text only; approval and an unchanged edit keep it.
- A post can name up to 8 nights outside its week (`week_watch_names`, the book of `post_nights`). A mark takes the named nights first,
  in 8 places of their own beside the 16 of the week, and the post stays watched until its last named night is over. A new list takes a
  new mark with the next text, also with the same text.
- A row is measured from what people read when the post is online, else from the text as written.
- A new text that is rejected gives up only itself. The text online stays, so its watch and its row stay; a post that is not
  online is watched no longer.
- An event that is hidden now is never named. An event pushed out of the 128 places is "not watched", never "removed".
- An event that is over by both its old and its new time gives nothing, but for a named night of a post that is not online: that it was
  removed, hidden or cancelled is told, because it holds the post.
- The row of the named nights follows the post as in the book of `posting_content`: kept from the approval until the post is online, withdrawn or
  rejected. It is also free when the post is watched no longer (`week_watch_expire`), or online without a place here.
  A free row is given away only for another list; a withdrawn or rejected post gives its row before one that is online.
- `week_watch_full` counts each watched post, with or without a list, until its seven days and its named nights are over. Being online frees no
  place, so a new list can be refused while 32 posts that are online are still watched.
- It never holds a post back and never changes one: `shared/post_week` does that.
- `show` says it in one `week:` line, and what the line says is part of the sheet's hash
  (`week_watch_sheet_sum`): every change, also those behind "and more", in the order of the event ids. So an event that
  changes between `show` and `approve` ends that sheet. Without a line the hash is what it was before.
- An event that begins between `show` and `approve` leaves the line by the clock. The old hash is then refused once
  although nobody did anything; `show` again gives the new one.

The rows are raised by `posting_alerts`, the words are written by `week_words`, and the chat is told of the changes of
the post's own brand by `notices`.

## Event facts and places

Each event fact carries its source number in a `posting_event_times` table; only the newest fact of each kind counts,
whatever order it arrives in. A removal takes an event away only while the times hold no newer core, and a newer core
brings it back. A name newer than the removal stays. A core whose end is not after its start, a zero id and a name longer than 56 bytes are not taken.

The 128 places evict first an event that is over (longest over first), then an event without a core, then the event with
the farthest start; a new event farther than all held gets no place and increments `events_lost`.

Each search is bounded: finding an event scans at most 128 places, finding or clearing a gone id scans at most 64 gone
ids, checking a zero id scans 16 bytes, and the room scan visits 128 places. The event-time table holds 512 rows and
1,024 gone ids, as its own README says.

`week_watch_names_test` pins named nights in the mark, the 8 named and 16 week places, the week mark cut, expiry and
full until the last named night, a later move, a new list with the same text, the sheet sum, an empty list as none, the use of
the row through the life of a post, and what is told of a named night that is over.

