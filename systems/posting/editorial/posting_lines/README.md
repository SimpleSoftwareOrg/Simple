# posting_lines

Stateless line helpers of `editorial.posting_view`:

- a bounded text buffer. A piece that does not fit sets `overflow` and is not written. Numbers, ids, days, and text with
  control bytes turned into spaces.
- `posting_lines_event`: the calendar event `posting.content` holds for an id, or none.
- `posting_lines_append_images`: one `image: <variant> <https address>` line per picture name (32-byte slots), resolved as
  `posting.content` resolves it, else `image: <variant> (no address)`.
- `posting_view_put_past_end`, `posting_view_put_more`: the lines of a paged list; and the narrowing helpers.

It holds no state and reads only what the caller gives it. The tests of `editorial.posting_view` cover it.
