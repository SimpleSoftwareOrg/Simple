# `blockpage/lead`: tally and line wording for a leading block

A pure helper package for `lib/view/blockpage`. It adds the row counts across a block's `screenframe_source` entries without overflow and formats
the lead sentence:

- `blockpage_lead_add` saturates unsigned 64-bit addition at `UINT64_MAX`.
- `blockpage_lead_tally` makes one pass over `count` sources, setting `all_read` false on any failed or denied source, adding `before`,
  `json_len(rows)` and `rest` for row sources, and setting `unknown` when a source is `cut` with `rest == 0`.
- `blockpage_lead_words` writes `<total> <one|many>` or `More than <total> <many>` into a caller buffer, cleaning the noun to `limit` bytes with
  `blockpage_clean`.
- `blockpage_lead_box` writes the parts around a block that leads, `blockpage_lead_calm` the calm sentence of its first source; it returns how many
  parts this draws.
- `frame_state` is called directly via `lib/view/screenframe/screenframe_put.h`, which is exported by `//lib/view/screenframe:screenframe`.
- Bounds on hostile input: `blockpage_lead_tally` makes one linear pass of `count` steps with no nested loops.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_lead_sum_test` | saturating add, `UINT32_MAX` `before`/`rest` and overflow, zero/NULL sources, failed/denied/none/rows states, cut with and without known rest, singular/plural wording, truncation at 160 and 161 bytes |
