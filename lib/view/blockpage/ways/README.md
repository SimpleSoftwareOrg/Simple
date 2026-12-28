# blockpage/ways

Helper subpackage of `lib/view/blockpage` that emits the `_ways` footer row (or column below `small_below`) for earlier and later page links.

- Keeps both buttons borderless, at least 44 px tall (`juiRows: true`), with `arrowBack` / `arrowForward` icons and `juiTone: "accent"`.
- A lone way to the later one stands at the right edge (`justify` end), a lone way to the earlier one at the left: a side never changes its place.
- Uses `spoken` for accessibility labels when provided, otherwise falls back to the visible day text path.
- No loops, no allocation, fixed static string tables.
