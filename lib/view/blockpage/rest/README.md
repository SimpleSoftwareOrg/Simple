# `blockpage/rest`: the rest of a list below its rows

A pure helper package for `lib/view/blockpage`. It writes the shared `_more` and `_next` parts and the data entry at the end of a list source:

- With `next_answered` and a known count of remaining rows: one borderless `Button` (`_next`) whose data-bound words are `Show <N> more` when `N <= rows`, or `Show the next <rows> of <N>` when `N > rows`. The words of the button have the tone `accent`, the sentence has none. The action stays `_next` with `list` and `after`.
- `rows` in the two words above is what one press brings: the `rows` of the document (1 to 40, else 40), or fewer when the list is asked with a smaller `limit` (`screenframe_source.batch`, 0 when it has none).
- With `next_answered` and an unknown count (`cut` with `rest == 0`): one borderless `Button` whose words are `Show the next ones`, with no sentence beside it (`note: []`).
- Without `next_answered` (or when `ends_here`, the source name exceeds 15 bytes, or the last row id fits no address): no button (`next: []`) and the caption sentence (`<N> more <one|many>. Ask Claude for the whole list.` or `There are more <many>. Ask Claude for the whole list.`).
- With nothing shown or nothing left: `'more':[]`, no button, and no sentence.
- The screen reader hears only the button words when the button is shown, because `note` is empty and `_next` carries no extra `@accessibility` label.
- No loops inside `blockpage_rest`; `blockpage_rest_write` runs in constant time over the source metadata and last row.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_rest_test` | button wording for `0`, `1`, `3`, `rows`, `rows + 1`, `34`, `40`, `41`, and unknown rest; `rows` clamping (`1..40`); `shown == 0`, none left, sentence fallback, numeric row id, and `_next` action shape |
