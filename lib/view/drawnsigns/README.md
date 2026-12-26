# lib/view/drawnsigns

Classifies each visible sign of a UTF-8 text as drawn by the renderer's own fonts, drawn by the browser through a known bundle's emoji
ranges, or not shown. Pure, static memory, no allocation.

## Bundle table

`drawnsigns_of(mark)` looks up a static table of known bundles. Unknown, empty, or longer marks return `NULL`.

| Mark | Ranges | Places per page |
|---|---|---|
| `aedb2173ca53` | `U+2190..U+2BFF`, `U+1F000..U+1FAFF` | 100 |

A new bundle needs its own row: read its ranges from `js/signs.js` of that bundle, never copy the row above. The test
`clubd_club_page/the_signs_of_the_renderer_in_use_are_known` takes the mark from `club.html` and turns red when the club serves a bundle
that has no row here.

## Walking a text

`drawnsigns_walk_begin` and `drawnsigns_walk_next` walk a text once, one grapheme-like sign at a time, without storing a list of signs:

- `start` and `bytes` slice the exact bytes of the input text. Concatenating every slice returns the input unchanged.
- `number` counts from 1. Line breaks (`\n`, `\r\n`, lone `\r`) report `line_break = true` and `number = 0` and do not advance the counter.
- `kind` is `DRAWNSIGNS_FONT`, `DRAWNSIGNS_BROWSER`, or `DRAWNSIGNS_NOT_SHOWN`.
- A sign is `DRAWNSIGNS_FONT` when `screenframe_plain` on that single sign returns `false` and writes back the exact same bytes (when
  `letters` or `letters->signs` is `NULL`, ordinary valid signs count as `DRAWNSIGNS_FONT`).
- Keycaps (digit, `#`, or `*`, optional `U+FE0F`, then `U+20E3`) are always `DRAWNSIGNS_NOT_SHOWN` with `keycap = true`, even when the fonts
  have the digit.
- Lone `U+200D`, `U+FE0F`, `U+20E3`, skin tone (`U+1F3FB..U+1F3FF`), tag bytes (`U+E0020..U+E007F`), or unpaired regional indicators
  (`U+1F1E6..U+1F1FF`) are always `DRAWNSIGNS_NOT_SHOWN`.
- Hidden code points (`json_utf8_hidden`) and controls (`<= 0x1F`, `0x7F`, except line breaks) are `DRAWNSIGNS_NOT_SHOWN` with `hidden = true`.
- Combining marks are `U+0300..U+036F`, `U+0483..U+0489`, `U+1AB0..U+1AFF`, `U+1DC0..U+1DFF`, `U+20D0..U+20FF` without `U+20E3`, and
  `U+FE20..U+FE2F`.
- Emoji sequences follow `json_utf8_in_emoji` for `U+200D` and `U+FE0F`, skin tones after emoji bases, paired regional indicators, and the
  three tag flags from `screenframe_judge.c`. A sequence longer than 32 code points is `DRAWNSIGNS_NOT_SHOWN`.

## Reporting missing signs

`drawnsigns_report_add` keeps the first 5 missing signs and counts the total. `drawnsigns_sentence_len` and `drawnsigns_sentence_write`
format:

`\n(This page cannot show sign no. 3: keycap 1; sign no. 17: U+203C; and 4 more.)`

With 1 to 5 signs, `; and N more` is omitted. `DRAWNSIGNS_SENTENCE_MAX` (270 bytes) bounds the worst-case sentence for any `uint32_t`
counts and Unicode code points (`_Static_assert`).

## Loop bounds

- `drawnsigns_walk_next`: advances `walk->place` by at least 1 byte on every step.
- `drawnsigns_take_cluster`: advances `cluster.end` by at least 3 bytes per emoji modifier/join step and by at least 2 bytes per combining
  mark; never steps back. `json_utf8_in_emoji` inspects at most 2 code points back and 1 ahead.
- `drawnsigns_tag_flag_bytes`: checks 3 fixed 28-byte tag flag strings at `place` with no scan ahead.
- `drawnsigns_in_list`: scans at most 7 combining ranges or 2 bundle ranges.
- `drawnsigns_of`: scans 1 table entry.
- `drawnsigns_sentence_len` / `drawnsigns_sentence_write`: loop at most 5 items; decimal/hex loops run at most 10/8 iterations.

## What `drawn` does not promise

This module cannot tell whether the viewer's device has an emoji font. A missing glyph box on the device is a matter of display and changes
no text and no hash. A caller sets `drawn` only for the bundle it actually serves and only when the page declared that its emoji have
pictures.
