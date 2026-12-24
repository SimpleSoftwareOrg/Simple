# posting_lines

Stateless line helpers of `editorial.posting_view`:

- a bounded text buffer. A piece that does not fit sets `overflow` and is not written. Numbers, ids, days, lengths of time, and text with
  control bytes turned into spaces.
- `posting_lines_event`: the calendar event `posting.content` holds for an id, or none.
- `posting_lines_title`: the title of a post as `show` prints it, or what stands in its place.
- `posting_lines_append_images`: one `image: <variant> <https address>` line per picture name (32-byte slots). The address is the one
  the service gets, with the channel's picture prefix (`posting_content_picture_out`). A picture that will not go out says so:
  `image: <variant> (no address)` for a post of a calendar event; for a composed post `(will not be sent: ` and one of
  `no picture of this name is stored)`, `no picture folder is set)`, `its address is outside the picture folder)`. A stored address that
  is too long with the prefix, or is the picture folder itself: `(will not be sent: its address cannot take the channel's picture prefix)`.
- `posting_view_put_look_first`: the one sentence before every step that a person does by hand on a message whose number a person typed.
  Every module that names such a message uses it.
- `posting_view_put_past_end`, `posting_view_put_more`: the lines of a paged list; and the narrowing helpers.

It holds no state and reads only what the caller gives it. `posting_lines_images_test` and the tests of `editorial.posting_view` cover it.
