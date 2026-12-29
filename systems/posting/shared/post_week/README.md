# post_week

A post without an event of its own (a hand-written one, the weekly message) names events in its text. Its approval holds only as long as
those events stay as they were.

At the approval `post_week_agreed` notes which seats of the event book hold a public event of the seven local days from the post's start:
one bit for each seat. When the event in such a seat changes (start, end, name, called off or on, hidden) or goes, the post gets the mark
`POSTING_ROUTE_WEEK_CHANGED`, and it keeps it until the next approval. Moved back is not an approval.

- An event that came after the approval holds nothing, nor does one that was moved into the week after it, nor one that began before the
  week and still runs. `alerts` lists the first two.
- Up to 8 nights outside the week can be named (`names`, the book of `post_nights`). A named public night that is not over is agreed like
  one of the week. `post_week_named_why` gives the first named night that is removed, hidden or without a seat; a named night without a
  seat makes `post_week_is_followed` false.
- An event of the week that is over at the approval is not agreed, and what is over before and after a change holds nothing.
- `post_week_note_night` looks a named night up by its id, so it needs no seat. After the approval and until the post is online the post is held when
  the night is removed, hidden or cancelled, over or not, and when its end moves while the old or the new end is not over. The seat, when
  there is one, still holds what was before; `after` is what the calendar says now, NULL when the event was removed.
- For a night that is over and stays over, another time or another name holds nothing, with or without a seat. Without a seat nobody knows
  whether a night was hidden or cancelled before: every fact that says so holds, also a repeated one. An end that was never known
  (`POST_NIGHTS_END_UNKNOWN`) counts as no change.
- A post whose list was given up when all its nights were over (`POSTING_BOOK_NAMES_OVER`) has no ids to compare. Each night of the past that is
  removed, hidden, cancelled or moved out of the past counts as one of its own: the list has to be given again, and an approved post is held.
  `post_week_was_over`, asked before the fact is taken, says whether a night was over or removed, also when `posting_event_times` gave its row
  away and only keeps its id (the newest 1,024 of these; a night forgotten there counts as new).
- `post_week_use_of` says how far a post is, for its row in `post_nights`: withdrawn is stopped, on the channel is online, rejected without that is stopped,
  a draft is a draft, all else waits.
- Seats of agreed events are not given to others (`posting_event_book_place`).
- `post_week_is_followed` is false when an event that may lie in the week has no seat, or a seat without its start. Such a post does not
  go out. That needs more than 128 coming events. An event that got no seat gets one only with its next fact: change it in the calendar once.
- When the 512 rows of `posting_event_times` were full once (`refused` above 0), no post without an event can be approved any more.

The caller feeds only facts that the event book took, so a fact that arrives late or out of order changes nothing.

`tests/post_week_names_test.c` (suite `post_week_names`) checks the named nights: an outside night is agreed by
name and an inside one counts once, hidden or ended nights are skipped, later, longer, renamed, cancelled or hidden
named nights mark `POSTING_ROUTE_WEEK_CHANGED`, the same with and without a seat, over or not, what was off already holds nothing, only a post that
waits is held, a list given up is asked for after a change of the past, a named night without a seat is not followed, `post_week_named_why`
names the first off night, a missing names book names nothing and an event post agrees to nothing. Its loops scan at
most 128 seats and 8 names once; `post_week_note_night` scans 32 rows of 8 names, and the 2,048 posts once for each row that it holds and once more for the lists given up.
