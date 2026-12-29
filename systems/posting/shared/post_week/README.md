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
- A named night that is over at the approval is agreed too, also when it is hidden then: its date may have been typed wrong. When it
  moves out of the past or is removed, the post is held. The removal of a night that only the week holds counts while it is not over.
- A named night that is over at the approval may have no seat, and then there is no bit for it. `post_week_woken` holds each approved post that
  names it when its end moves out of the past. It is called before `post_nights_note_end` writes the new end. A removal, or a change that
  stays in the past, is not seen without a seat; an end that was never known (`POST_NIGHTS_END_UNKNOWN`) counts as no change.
- Seats of agreed events are not given to others (`posting_event_book_place`).
- `post_week_is_followed` is false when an event that may lie in the week has no seat, or a seat without its start. Such a post does not
  go out. That needs more than 64 coming events. An event that got no seat gets one only with its next fact: change it in the calendar once.
- When the 512 rows of `posting_event_times` were full once (`refused` above 0), no post without an event can be approved any more.

The caller feeds only facts that the event book took, so a fact that arrives late or out of order changes nothing.

`tests/post_week_names_test.c` (suite `post_week_names`) checks the named nights: an outside night is agreed by
name and an inside one counts once, hidden or ended nights are skipped, later, longer, renamed, cancelled or hidden
named nights mark `POSTING_ROUTE_WEEK_CHANGED`, so do the removal of one that was over and the way out of the past without a seat, a named night without a seat is not followed, `post_week_named_why`
names the first off night, a missing names book names nothing and an event post agrees to nothing. Its loops scan at
most 64 seats and 8 names once; `post_week_woken` scans 32 rows of 8 names, and the 2,048 posts once for each row that it holds.
