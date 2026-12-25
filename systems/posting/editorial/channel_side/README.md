# channel_side

Pure words for `systems/posting`: which mode of a channel counts, and the one call that ends by hand or desk when only one side of the channel
still says so.

`channel_side_stay_of` says what a publication that was due means after a switch back: a person posts it, it stays unsent, or nothing;
`channel_side_publication_of` finds the one of a post's revision. `channel_side_put_ahead`, `channel_side_put_due`, `channel_side_put_step` and `channel_side_put_more` are the words of that answer about the posts that were due.
`channel_side_put_more_going` counts the posts that go out and had no room: `waiting` does not list a planned post, so it names `where` and `show`.

`channel_side_put_mode` writes the lines for the answer of `posting_channel_set` and `posting_channel_desc_set`. `channel_side_put_note` writes
the same call at the end of a row in `alerts` or `waiting`, and says that the call does not send that post. Both write nothing about a side
when the two sides agree. The rule itself is in `shared/posting_channel_mode`.
