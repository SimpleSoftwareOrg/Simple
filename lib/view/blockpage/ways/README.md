# blockpage/ways

Helper subpackage of `lib/view/blockpage` that emits the `_ways` footer row (or column below `small_below`) for earlier and later page links.

- Keeps both buttons borderless, at least 44 px tall (`juiRows: true`), with `arrowBack` / `arrowForward` icons and `juiTone: "accent"`.
- Preserves side placement when only one neighbour is present by inserting an empty `_ways__gap` spacer before `_later_row` in wide mode.
- Uses `spoken` for accessibility labels when provided, otherwise falls back to the visible day text path.
- No loops, no allocation, fixed static string tables.
