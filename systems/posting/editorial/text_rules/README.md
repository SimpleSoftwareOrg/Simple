# text_rules

Stateless UTF-8 text scanner for restricted club terms and forbidden prices. Pure functions, no allocation, no module state, no `ev_module`.

## What it reads

- **UTF-8 and case folding**: strict RFC 3629 via `lib/fmt/jutf8`. Case folding covers ASCII `A-Z` and Cyrillic `U+0410..U+042F`. Word characters are ASCII letters, digits, `_`, and Cyrillic `U+0400..U+04FF`.
- **Spaces and unseen signs**:
  - Hard spaces: ASCII space and tab.
  - Soft spaces: Unicode blanks from `json_utf8_blank` outside ASCII (`U+00A0`, `U+1680`, `U+2000..U+200A`, `U+202F`, `U+205F`, `U+2800`, `U+3000`).
  - Unseen signs: `json_utf8_hidden` signs that are not part of an emoji (`!json_utf8_in_emoji`), so family and ZWJ emoji stay whole.
  - Line breaks: `LF`, `CR`, or `CR LF` (counted as one break). Two or more breaks separate paragraphs and do not match a space.
- **Terms (`text_rules_scan_terms`)**: soft spaces and unseen signs may be read as nothing inside a word or as one space between words and at word boundaries. Runs of spaces, tabs, and at most one line break count as one space. On ties at the same offset the longest match wins. `match_offset` and `match_len` span from the first matched sign to the last, unseen signs inside the span included.
- **Prices (`text_rules_scan_prices`)**:
  - Amounts with up to 9 digits (`20`, `20,50`, `20.50`, `20.-`, `20,-`, `20.–`, `20,–`, `1 200` with 1..3 leading digits before a 3-digit group) before or after `€`, `$`, `£`, `EUR`, `USD`, `GBP`, `euro`, `euros`, `евро`, `евра`, `dollar`, `dollars`, `долар`, `долара`, `BGN`, `lv`, `lv.`, `лв`, `лв.`, `лев`, `лева`. `€`, `$`, and `£` require no boundary on either side (`€20pp`, `$20k`, `€20p.p.`, `US$ 20`); `EUR`, `USD`, `GBP`, `BGN`, `lv`, `lv.`, `лв`, `лв.` match glued or separated (`lv.20`, `лв.20`); word currencies (`euro`, `euros`, `евро`, `евра`, `dollar`, `dollars`, `долар`, `долара`, `лев`, `лева`) require a separator before a following number. Ranges and lists (`20-30 лв`, `20/30 €`, `20 or 30 euro`, `20 или 30 евро`, `20, 30 or 40 EUR`) are matched whole.
  - Lines starting with `Entry:` or `Вход:` (optional horizontal spaces before the label and before `:`) that contain a number later on the same line, excluding clock times (`22:00`, `22:00 ч.`, `22.00 h`, `22.00 ч`, `22 h`, `22h`, `22 ч`, `22 ч.`, hours `0..24`, `24:00`), dates (`3.12`, `3.12.2027`, `31 December`, `31 Dec`, `December 31`, `31 декември`, `1 януари 2027` in English full/3-letter or Bulgarian full), ages (`18+`), and numbers of more than 9 digits.
  - Phrases: `free entry`, `free entrance`, `вход свободен`, `свободен вход`, `безплатен вход`, `входът е свободен`, `входът е безплатен`.
- **Quote (`text_rules_quote`)**: copies `text[offset .. offset + length)` into caller buffer, stripping unseen signs (keeping emoji intact), capped at 60 visible signs with `...` on truncation at a whole sign boundary.

## Search bounds

- **UTF-8 lookback** (`text_rules_prev_sign`): inspects at most 4 bytes backwards. Emoji context (`json_utf8_in_emoji`) inspects at most 2 signs back and 1 ahead.
- **Soft and separator runs** (`text_rules_skip_soft`, `text_rules_skip_sep`): each keeps a 1-entry cache in `text_rules_cursor`, so repeated queries from the same word or inside the same soft run across all terms walk a run once.
- **Term scan** (`text_rules_scan_terms`): tries non-separator-leading terms only at left word boundaries, and separator-leading terms only at the start of a separator run.
- **Number and range chains** (`text_rules_scan_prices`, `text_rules_match_number`, `text_rules_extend_range`): when a digit run exceeds 9 digits or a range/list chain ends without a currency, the outer scan jumps past the entire run (`skip_to`), so digits and chains are scanned once. Optional `.-` / `,-` (and U+2013) tails are part of `run_end` and skipped once.
- **`Entry:` / `Вход:` lines** (`text_rules_entry_line_at`): checked only once at the true start of each line (`at_line_start` is cleared immediately after the check), and its inner loop stops at the line break. Hour suffixes and the fixed 35-entry month table (`text_rules_dates.c`) advance past each matched date or hour.
- **Free phrases and currencies**: fixed tables (7 phrases, 19 currency entries) checked only at word starts (or symbol sites for `€`, `$`, and `£`).
