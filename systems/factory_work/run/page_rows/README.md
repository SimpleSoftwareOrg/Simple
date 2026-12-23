# factory_work/run/page_rows: rows of a text for a page

Cuts text into rows and parts for a screen or a tool reply (#302). Pure. `../patch_page` and `../said_page` use it.

- A row has a first character that says whose it is (`#` ours, a space or `+`/`-` theirs) and at most `width` bytes. A longer line goes
  on in further rows after a three-dot sign. With `digits` set, `number` stands after the first character, right-aligned (0 gives
  blanks). A part ends at `rows` rows or `bytes` bytes, whichever comes first.
- `page_rows_put` writes the whole text; `page_rows_quote` puts stars over what `hide_step` calls hidden and counts the places.
- Letters nobody sees are named: `<tab>`, `<U+202E>`, `<0xFF>`, and `<U+0020>` for a space at the end of a line. A text that has such
  a mark of its own is shown with `<U+003C>` first, so the two never look the same.
- `page_rows_telling` says whether a line has something that looks like a key or a path of this machine; `page_rows_mark` keeps the
  first 6 line numbers and the count.
