# posting_book

The rows of `posting_content` for one post and one publication, and which row a new one gets. Plain values, no state and no
events: `posting_content` keeps the two tables and calls these functions.

- `posting_book_post`, `posting_book_pub`: one row. The state numbers are those of the editorial catalog;
  `posting_content` checks at build time that every number and size here is the catalog's.
- `posting_book_find_post`, `posting_book_find_pub`: the row of an id, else a number past the table. The used mark is checked first and the
  first eight bytes of the id are compared before the whole id, so a used row of another id costs a few instructions; at most 2,048 posts and
  4,096 publications are scanned.
- `posting_book_find_revision`: the same, only when the row holds that revision.
- `posting_book_count`: how many rows are used, and how many publications are final.
- `posting_book_note_live` marks the post of a publication that is online: its text of now, or an older one.
- `posting_book_set_number` replaces the number of the message; one that is too long changes nothing.
- `posting_book_place_post`: the row of a known post, else a free row, else a number past the table. No post ever gives up its
  row: an approved or planned post without one would not be sent, and the correction of a live one would go out as a second post.
- `posting_book_place_pub`: the same for a publication. A sent message never gives up its row: without it an approved correction would
  find no message to change.
- `posting_book_out_of`: is a message of this post online on this channel, without the caller's own one? The strongest answer wins:
  `ONLINE`, `LEAVING` (its deletion is asked, held or lost), `MAYBE` (a call is out or lost, or a person has the job), `NONE`. `is_unwanted`
  says that an online one was to be deleted and stays there. A change has a row of its own and never counts by itself. `has_room` tells
  whether another message finds a row; a full table never hides a message. `posting_book_out_of_text` leaves out the message of the text
  itself, `posting_book_out_of_message` that of a row. `posting_book_older_live` is the same answer in the words of `older_live`.
- `posting_book_note_call`, `_call_ended`, `_settled`, `_arrived`, `_deletion`, `_replaced`, `_unwanted`: what sets and clears these facts. `posting_book_note_late_change`: a
  correction that lands late takes over what became of the deletion of its message, so a withdrawal stands for the new message too.
- `kept`, in the row of a post: the hash of its content of now, while it is approved. `posting_content` computes it in every fold that can
  change it.
- `posting_book_is_unclear`: the answer to this send was lost, or (`with_answer`) it is known to the channel and not yet told, or a
  worker of a desk run holds it. `posting_book_other_send`: such a publication of another revision of the post, or `NULL`.
- `posting_book_is_out`: this publication is live and was not closed as gone, nor replaced by a newer one. It never goes out a second time.
- `posting_book_online`: the publication is live and was not closed as deleted by hand (`is_closed`).
- `posting_book_sent`, in the row of a publication: what was sent. `known` says which values are there: the start and the hashes of title and
  text (`opening_hash`: the first `opening_bytes` bytes, at most 64), all as of `pub_due`, and the place. A correction has the place of the message it
  changes. What the log cannot give is not known, never today's value. `posting_book_sent_online`: the values of the publication that is
  online, so a send that is not confirmed changes nothing. `posting_book_fill_sent` fills only what is not known yet.
- `posting_book_without_number`: the newest such publication of a draft or stale post on an API channel that has no number, or `NULL`. A row
  marked `is_unnumbered` counts too: it was noted as online without a number, so the number it was sent with is no longer relied on.
  `posting_book_take_live` sets and clears the mark.
- `posting_book_message_of`: the row that holds the number of the message: its own, or for an edit the newest of the same post and channel.
- `posting_book_sent_place`: the place a publication was sent to, and whether the test bot sent it (`is_test`), or `NULL` when it is not known.
- `posting_book_start_post`, `posting_book_start_pub`: a new revision of a post, a planned publication. `start_pub` returns true when the row
  already holds what was sent before (the same publication again), so it is not filled a second time.
- `posting_book_end_live`: the post was withdrawn. `stays_online` is a channel that cannot delete: then it is kept as online
  (`POSTING_BOOK_LIVE_KEPT`). Everywhere else its message is on the way out (`POSTING_BOOK_LIVE_LEAVING`): it counts as online until the
  deletion is confirmed or a person says that it is gone. `posting_book_note_leaving` is the same for a deletion that is asked, unless a
  newer revision is online; `posting_book_still_leaving` for a late correction of such a message.
  `posting_book_take_offline`: it is gone, unless a newer revision is online.
- A message on the way out that a look finds once more stays on the way out. A newer text that went out beside it can be corrected.
- `posting_book_note_withdrawn`: the post was withdrawn while a send of it was on its way. The row of the send keeps the reason (`withdrawn_for`),
  because a new text replaces the state of the post before the answer comes. `posting_book_withdrawn_send`: the call of such a send is under way.
- `posting_book_is_being_sent`: a send of the post through the API waits for its answer (its call has left, `outcall.go`, and no `channels.ended` said
  that nothing went out). A call that waits for the pause of its bot has not left: until then the post is not being sent. A revision can be left out: a planned text does not wait for itself. A job of a desk worker does not count here, and neither does a
  send that was withdrawn: its message is deleted when it comes, and the new text waits for that (`posting_book_withdrawn_send`).
- `posting_book_note_again`, `posting_book_note_told_gone`: the post may be online twice (`sent_again`).
- `posting_book_sends_picture`, `posting_book_picture_online`: the message goes out with a picture; the one that is online has one.
- `posting_book_start_revision` clears a row for the next text of a post and keeps what is still true: what is online, the
  approved button, the settings at the approval, since when its place is approved, and why an earlier approval was lost. A
  row of another post keeps nothing.

`posting_book_verdict.h` holds `posting_content_approval`, what `posting_content` answers about the approval of a post, and the parts of
that answer that only need the row: `posting_book_note_post` copies what the row knows, `posting_book_edit_why` says why an edit may not
go out (another hash, or another title, start or end of the event than at the approval: `approved_around`),
`posting_book_start_of` is the event's start, else the one the text was written for, `posting_book_pictures_kind` says whose
pictures a post has, and `posting_book_waits_to_go` is true for an approved send that is not online yet.
