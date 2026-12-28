# posting_out

Pure helper: may the approved text of a post go out as a new post? It reads `posting.content` only. No state, no clock.

- `posting_out_text_of(state, post_id)`: what else of this post is online (`posting_content_out_of_post`), how far its own message is
  (`posting_out_own`), whether this text changes the old message, whether the channel can change or delete that one, and whether a person
  posted it (`is_by_person`).
- `posting_out_is_handed`: its message waited when the channel was set to be worked by hand (`posting_book_note_handed`), or it is
  a post for a person, or its time came while the channel was worked by hand and no message was made (`posting_book_keep_back`), or an
  older text of the post still has an open manual pack (`posting_out_has_open_pack`). Simple does not send it any more, also when the
  channel is back at its API. Only for an open post: a withdrawn one gets no such word.
- `posting_out_has_open_pack`: an older publication of the post, on its channel, still waits in an open manual pack. A single scan is
  bounded by `POSTING_CONTENT_PUBS_CAP` (4096), with constant work per slot.
- `posting_out_is_online`: the approved text itself is online, whoever posted it. `schedule` refuses it: it would go out a second time.
- `posting_out_way_is_free`: nothing of the post is or may be online, and there is a free row for its message. `schedule`, the week and the
  rhythm ask it before they plan a time.
- `posting_out_is_held_back`: the way is not free, or the approved text once found something online, when it was approved or while it
  waited, or the sender refused it. Such a text never gets a time by itself again, also when the way is free later: a person calls
  `schedule`, or approves a new text.
- `posting_out_may_drop_text`: `reject` may give up this approved text. True only while a wanted post is online beside it and nothing of
  the text was sent: it has no message of its own, or its change was closed with nothing sent. False while its message is on its way,
  lost, online or was refused by the channel, and while no older post is online.
- `posting_content_busy_of`: how many posts of a channel are planned, on their way or live.
- `posting_content_goes_nowhere`, `posting_content_has_no_place`, `posting_content_change_has_no_place`: the post has no destination.
  They read the same route as the approval check, so the lists, `schedule` and `approve` cannot disagree. Manual and desk channels
  never ask for a place.
- `posting_out_gets_its_place`: the approved post goes nowhere now and has a place with the ids of this call (`posting_out_first`): the first
  destination releases it. Not for a post whose place only changes: that one needs a new approval.
- `posting_content_would_go_nowhere`: the same as `posting_content_goes_nowhere`, but for the time when the channel is at the API, whatever
  its mode is now. The answer of a switch back asks it before the new mode is folded.
