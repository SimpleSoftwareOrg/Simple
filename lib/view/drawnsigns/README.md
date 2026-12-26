# lib/view/drawnsigns

Classifies each visible sign of a UTF-8 text as drawn by the renderer's own fonts, drawn by the browser through a known bundle's emoji
ranges and verified Unicode table, or not shown. Pure, static memory, no allocation.

## Bundle table

`drawnsigns_of(mark)` looks up a static table of known bundles. Unknown, empty, or longer marks return `NULL`.

| Mark | Ranges | Places per page |
|---|---|---|
| `aedb2173ca53` | `U+2190..U+2BFF`, `U+1F000..U+1FAFF` | 100 |

A new bundle needs its own row: read its ranges from `js/signs.js` of that bundle, never copy the row above. The test
`clubd_club_page/the_signs_of_the_renderer_in_use_are_known` takes the mark from `club.html` and turns red when the club serves a bundle
that has no row here.

## Generated emoji and composition tables

`emoji_table.py` (Python 3 standard library) reads `emoji-test.txt` (not in the repository, give its path) and writes `src/drawnsigns_table.h`
and `src/drawnsigns_table.c`. It refuses any other SHA-256; `--check` verifies both files match byte for byte and validates every line
of the input both ways (4,649 lines up to Emoji 14.0 shown, 523 lines above Emoji 14.0 refused).

| Field | Value |
|---|---|
| Source file | `emoji-test.txt` Version 17.0 |
| Source SHA-256 | `1d8a944f88d7952f7ef7c5167fef3c67995bcae24543949710231b03a201acda` |
| Highest Emoji version | `14.0` |
| Non-emoji symbols (named ranges in `emoji_table.py`) | Python `unicodedata.ucd_3_2_0` (`3.2.0`): `U+2190..U+21FF`, `U+2460..U+2473`, `U+24EA..U+24FE`, `U+25A0..U+25FF`, `U+2600..U+27BF` |
| Canonical composition (`U+00C0..U+017F`, `U+0400..U+045F`) | Python `unicodedata` (`15.0.0`) |
| Shown-sequences SHA-256 (`\n` separator, 40,609 bytes) | `9a1154abadc97053e04d42b87d45ec0cd1e305ebd1f6e27b2cd4d43ae7c3045e` |

When writing the table anew, run `python3 lib/view/drawnsigns/emoji_table.py <path/to/emoji-test.txt>`, copy the printed `sha256` (and
counts, bytes, and byte length of the hashed list) into `tests/drawnsigns_digest_test.c` and this file, then run
`python3 lib/view/drawnsigns/emoji_table.py <path/to/emoji-test.txt> --check`.

The table is made from data files of Unicode, Inc. (`emoji-test.txt`: © 2025 Unicode®, Inc.). Their licence, the Unicode License v3, is in
`LICENSE-unicode.txt` beside this file.

Packed table size in the program: **5,582 bytes** (limit 24,576 bytes):

| Table | Entries | Size (bytes) |
|---|---|---|
| `drawnsigns_single_ranges` | 98 ranges (1,830 signs) | 784 |
| `drawnsigns_toned_ranges` | 42 ranges (129 bases, 645 toned signs) | 336 |
| `drawnsigns_flag_pairs` | 258 sorted `uint16_t` pairs | 516 |
| `drawnsigns_join_parts` | 496 `uint32_t` code points | 1,984 |
| `drawnsigns_join_rows` | 225 sorted rows (219 plain + 1,130 toned = 1,349 sequences) | 900 |
| `drawnsigns_compose_pairs` | 177 sorted pairs | 1,062 |

## Walking a text

`drawnsigns_walk_begin` and `drawnsigns_walk_next` walk a text once, one grapheme-like sign at a time, without storing a list of signs:

- `start` and `bytes` slice the exact bytes of the input text. Concatenating every slice returns the input unchanged.
- `number` counts from 1. Line breaks (`\n`, `\r\n`, lone `\r`) report `line_break = true` and `number = 0` and do not advance the counter.
- `kind` is `DRAWNSIGNS_FONT`, `DRAWNSIGNS_BROWSER`, or `DRAWNSIGNS_NOT_SHOWN`.
- When a bundle is set and `letters` is `NULL`, `letters->signs` is `NULL`, or `screenframe_letters_known(letters)` is `false`, every
  visible sign is `DRAWNSIGNS_NOT_SHOWN`; line breaks and cluster borders stay unchanged. Walking with `bundle == NULL` and `letters == NULL`
  keeps borders only.
- A sign is `DRAWNSIGNS_FONT` when `screenframe_plain` on that single sign returns `false` and writes back the exact same bytes.
- A sign is `DRAWNSIGNS_BROWSER` only when every non-glue code point is inside the bundle's ranges AND the sign is in the generated table:
  - single emoji of `emoji-test.txt` up to Emoji 14.0 (any status except `component`), with at most one `U+FE0F` where `json_utf8_in_emoji`
    allows it, or an assigned Unicode 3.2.0 symbol in `U+2190..U+21FF`, `U+2460..U+2473`, `U+24EA..U+24FE`, `U+25A0..U+25FF`, or `U+2600..U+27BF`;
  - the 258 regional indicator flag pairs of the file;
  - the 3 tag flags (`gbeng`, `gbsct`, `gbwls`);
  - the 225 ZWJ sequences stripped of `U+FE0F` and skin tones, matching exact allowed skin-tone positions (plain allowed only when the
    file has an untoned entry; the 6 two-hand/couple sequences that omit equal-tone ZWJ forms require different tones);
  - skin tones only behind the 129 bases that have a toned line in the file.
- U+2764, U+2714, U+2665, U+27A1, U+25B6 and U+2716 without U+FE0F count as shown; the renderer may draw them in colour or in one colour, the sign is the same.
- Refused as `DRAWNSIGNS_NOT_SHOWN` (keeping cluster borders as one sign, reporting the first code point): Emoji 15.0+ signs, unassigned
  code points (`U+1FAFF`, `U+1F02B`, `U+2B96`), non-emoji mathematics, technical signs, control pictures, box drawing, braille (`U+2800`,
  `U+2801`), other arrows (`U+27F6`), other enclosed signs (`U+249C`), unknown flag pairs (`U+1F1FD U+1F1FD`), unlisted ZWJ joins, skin tones
  on bases without toned entries, skin tone on only one of two joined people, families with skin tones, untoned or equal-tone two-hand
  handshakes, keycaps, lone glue, hidden/control bytes, and sequences longer than 32 code points.
- `drawnsigns_compose_sign(letters, piece, out)` maps a 2-code-point letter + combining mark to its unique canonical precomposed letter in
  `U+00C0..U+017F` or `U+0400..U+045F` when `letters` draws that composed sign.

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
- `drawnsigns_range_has`: binary search, at most 7 iterations (98 single ranges) or 6 iterations (42 toned ranges).
- `drawnsigns_flag_has`: binary search, at most 9 iterations (258 flags).
- `drawnsigns_join_find`: binary search, at most 8 iterations (225 rows), each comparison checks at most 4 code points.
- `drawnsigns_compose_find`: binary search, at most 8 iterations (177 pairs).
- `drawnsigns_table_has_single` / `drawnsigns_table_has_toned` / `drawnsigns_table_has_flag` / `drawnsigns_table_has_join` /
  `drawnsigns_compose_sign`: stay in `src/drawnsigns_table_find.c`.
- `drawnsigns_kit_table_knows`: scans at most 32 code points in a single sign (test helper in `tests/drawnsigns_kit.c`).
- `drawnsigns_kit_table_single_at` / `drawnsigns_kit_table_toned_at`: scan at most 98 / 42 ranges (test helpers in `tests/drawnsigns_kit.c`).
- `drawnsigns_of`: scans 1 table entry.
- `drawnsigns_sentence_len` / `drawnsigns_sentence_write`: loop at most 5 items; decimal/hex loops run at most 10/8 iterations.

## What `drawn` does not promise

This module cannot tell whether the viewer's device has an emoji font. A missing glyph box on the device is a matter of display and changes
no text and no hash. A sign without emoji (arrows, circled numbers, shapes, miscellaneous symbols, dingbats) counts as shown only in the named Unicode 3.2 ranges; nobody has measured which device
lacks which of these. A caller sets `drawn` only for the bundle it actually serves and only when the page declared that its emoji have
pictures.
