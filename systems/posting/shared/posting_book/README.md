# posting_book

The rows of `posting_content` for one post and one publication, and which row a new one gets. Plain values, no state and no
events: `posting_content` keeps the two tables and calls these functions.

- `posting_book_post`, `posting_book_pub`: one row. The state numbers are those of the editorial catalog;
  `posting_content` checks at build time that every number and size here is the catalog's.
- `posting_book_find_post`, `posting_book_find_pub`: the row of an id, else a number past the table.
- `posting_book_find_revision`: the same, only when the row holds that revision.
- `posting_book_count`: how many rows are used, and how many publications are final.
- `posting_book_note_live` marks the post of a publication that is online: its text of now, or an older one.
- `posting_book_set_number` replaces the number of the message; one that is too long changes nothing.
- `posting_book_take_live`: what `pub_live` says (`posting_book_seen`). A number of a look (`is_match`) is a possible match, unless Simple's own call
  was answered (`is_sent_number`); a look never replaces a number that is there, except by its other spelling. A look opens a closed
  publication again, but not one whose match a person refused (`is_refused`). `was_match` stays when the match is settled.
  The answer to a change (`due_utc` 0) is no look: a change has the mark of the message it changes, from `editorial.pub_follow_op`.
- `posting_book_place_post`: the row of a known post, else a free row, else the oldest stale, rejected or withdrawn post,
  else the oldest post. A post with a publication that is not final keeps its row; past the table when every post has one.
- `posting_book_place_pub`: the row of a known publication, else a free row, else the oldest failed one, else the oldest
  final one that is no open match (it stops a second send), else the oldest final one; past the table when none is final.
- `posting_book_is_unclear`: the answer to this send was lost, or (`with_answer`) it is known to the channel and not yet told, or a
  worker of a desk run holds it. `posting_book_other_send`: such a publication of another revision of the post, or `NULL`.
- `posting_book_online`: the publication is live and was not closed as deleted by hand (`is_closed`).
- `posting_book_sent`, in the row of a publication: what was sent. `known` says which values are there: the start and the hashes of title and
  text (`opening_hash`: the first `opening_bytes` bytes, at most 64), all as of `pub_due`, and the place. A correction has the place of the message it
  changes. What the log cannot give is not known, never today's value. `posting_book_sent_online`: the values of the publication that is
  online, so a send that is not confirmed changes nothing. `posting_book_fill_sent` fills only what is not known yet.
- `posting_book_without_number`: the newest such publication of a draft or stale post on an API channel that has no number, or `NULL`.
- `posting_book_message_of`: the row that holds the number of the message: its own, or for an edit the newest of the same post and channel.
- `posting_book_sent_place`: the place a publication was sent to, or `NULL` when it is not known.
- `posting_book_event_is_pinned`: a post in the table still names this event.
- `posting_book_start_post`, `posting_book_start_pub`: a new revision of a post, a planned publication. `start_pub` returns true when the row
  already holds what was sent before (the same publication again), so it is not filled a second time.
- `posting_book_end_live`: the post was withdrawn. `stays_online` is a channel that can edit but not delete: then it is kept as online
  (`POSTING_BOOK_LIVE_KEPT`). `posting_book_take_offline`: it was deleted, unless a newer revision is online.
- `posting_book_note_again`, `posting_book_note_told_gone`: the post may be online twice (`sent_again`).
- `posting_book_sends_picture`, `posting_book_picture_online`: the message goes out with a picture; the one that is online has one.
- `posting_book_start_revision` clears a row for the next text of a post and keeps what is still true: what is online, the
  approved button, the settings at the approval, since when its place is approved, and why an earlier approval was lost. A
  row of another post keeps nothing.

`posting_book_verdict.h` holds `posting_content_approval`, what `posting_content` answers about the approval of a post, and the parts of
that answer that only need the row: `posting_book_note_post` copies what the row knows, `posting_book_edit_why` says why an edit may not
go out (another hash, or another title, start or end of the event than at the approval: `approved_around`),
`posting_book_shown_hash` is what `show` prints and `approve` takes (the text's half and `around`, so title and end count on every channel;
for a post that changes the live message the second half is inverted, so a hash shown for a change never approves a new post),
`posting_book_start_of` is the event's start, else the one the text was written for, `posting_book_pictures_kind` says whose
pictures a post has, and `posting_book_waits_to_go` is true for an approved send that is not online yet.
