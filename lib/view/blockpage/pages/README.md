# `blockpage/pages`: the card of pages not in the bar

Pure helper used by `lib/view/blockpage` when `blockpage_lists_pages` is true.

- `blockpage_pages_head(out, count)` opens the `Card` `_pages` around the `Column` `_pages__in` with `juiRows: true` and lists `_page__0` through `_page__<count-1>`.
- `blockpage_pages_row(out, words, index, item)` emits one borderless button row with `arrowForward` (`juiTone: "quiet"`) at the right end.
  When `item->show_says` is true and `item->says` has visible text after `blockpage_says`, the row shows the title and a quiet caption line (`juiVerbatim: true`, `juiTone: "quiet"`, `variant: "caption"`), both cleaned with `blockpage_clean` to `BLOCKPAGE_PAGES_TITLE_BYTES` (160).
  The button carries `@accessibility.label` set to `<title>, <says>` so a screen reader announces both lines as one button.
  When `item->says` is absent or blank/hidden, or `show_says` is false, no empty line and no `@accessibility.label` are emitted.

Bounds: each loop runs at most `count` times (capped at `BLOCKPAGE_PAGES_MAX`, 15). Text cleaning is bounded by `BLOCKPAGE_PAGES_TITLE_BYTES` output bytes in a single pass of `blockpage_clean`.
