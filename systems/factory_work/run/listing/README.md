# factory_work/run/listing: the issue list as text

A helper of the `run` subsystem (#302). Pure: no I/O, no state. It reads what the `gh-issues` program prints, one line
`<number>\t<title>` for each open issue, and keeps it in the same form.

- `listing_read(bytes, len, list)`: at most 40 rows. A number has 1 to 8 digits and is not 0. A title must be valid
  UTF-8 and not empty; its control bytes become spaces, the characters that show as
  nothing or turn the reading direction are left out (`json_utf8_hidden`, but not the two signs inside an emoji;
  a title of only those is skipped) and it is cut to 120 bytes at a whole character. A line of any
  other form is skipped.
- `listing_next(text, from, row)`: walks a kept text; it gives the place after the row, or 0 when there is none.
- `listing_title(text, issue)`: the title of an issue, empty when the list does not have it.

The titles come from outside. They are shown and used as a pull request's title, never read as an order.
