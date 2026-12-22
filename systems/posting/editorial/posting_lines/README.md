# posting_lines

Stateless line helpers of `editorial.posting_view`:

- a bounded text buffer. A piece that does not fit sets `overflow` and is not written. Numbers, ids, days, and text with
  control bytes turned into spaces.
- `posting_lines_event`: the calendar event `posting.content` holds for an id, or none.
- `posting_lines_append_images`: one `image: <variant> <https address>` line per picture name (32-byte slots), resolved as
  `posting.content` resolves it (`posting_content_pictures_of`, `posting_pictures_pick`). A picture that will not go out says so:
  `image: <variant> (no address)` for a post of a calendar event; for a composed post `(will not be sent: ` and one of
  `no picture of this name is stored)`, `no picture folder is set)`, `its address is outside the picture folder)`.
- `posting_view_put_past_end`, `posting_view_put_more`: the lines of a paged list; and the narrowing helpers.

It holds no state and reads only what the caller gives it. `posting_lines_images_test` and the tests of `editorial.posting_view` cover it.
