# text_look

Pure helper that finds places a person should look at before approving a post text. It never refuses and never changes the text.

## Public API (`text_look.h`)

- `text_look_find(ask, out)`: scans `ask->text` left to right using `ask->words` (up to 64 `text_look_word_entry` items, 1 to 64 bytes each, single word) and `ask->title`. Writes up to 16 non-overlapping finds in text order into `out->finds`, true totals per kind into `out->counts[1..5]`, step count into `out->looks`, and sets `out->is_broken` when invalid UTF-8 is encountered (no find starts at or past the broken byte).
- `text_look_say(find, text, buf)`: formats one English line for a find with a quoted snippet (at most 40 visible Unicode code points, cut at a whole letter, unseen signs and control bytes left out, `"` escaped as `\"`, remaining control bytes replaced with space via `posting_view_buf_plain`):
  - `a link: "..."`
  - `a way to contact: "..."`
  - `a long dash: "..."`
  - `a delicate word: "..."`
  - `a delicate word beside a link, a contact or a price: "..."`
- `text_look_say_sum(out, buf)`: formats `look at N place(s) before you say yes` from the true total in `out->counts[1..5]`, or writes nothing when 0.

## Rules

- **Kind 1 (`TEXT_LOOK_LINK`)**: `http://` or `https://` up to space/line-end/unseen without trailing `. , ; : ! ? )`; `www.` with another dot in the host; bare domain ending in `.com`, `.org`, `.net`, `.bg`, `.eu`, `.de`, `.me`, or `.link` at a word start.
- **Kind 2 (`TEXT_LOOK_CONTACT`)**: mail address; `@name` of 3 to 32 ASCII letters, digits, `_`, or `.` at a word start; phone number starting with `+`, `00`, or `0` with 8 to 14 digits in all, single spaces/dots/dashes/slashes between, brackets around a group allowed, excluding dates, time ranges, and prices.
- **Kind 3 (`TEXT_LOOK_DASH`)**: `U+2013` or `U+2014` between word characters on the same line, excluding between two digits. `text_look_say` expands the quoted window around the dash to neighboring words; `offset`/`length` cover only the dash itself so finds never overlap.
- **Kind 4 (`TEXT_LOOK_WORD`)**: whole-word match against `ask->words`, Latin and Cyrillic case folding via `text_rules_fold_cp`, word boundaries via `text_rules_is_word_cp`. Excluded when fully inside an exact byte-for-byte match of `ask->title`.
- **Kind 5 (`TEXT_LOOK_WORD_OFFER`)**: a kind 4 find with a kind 1 or 2 find or a price (`text_rules_scan_prices`, the helper wrapped by `rules_check_prices`) on the same line or the next. Replaces the kind 4 find.

## Search bounds

- **UTF-8 validation**: one forward pass stops at the first invalid byte (`valid_len`).
- **Links and mail**: `domain_skip_end` skips failed dotted domain runs; `mail_no_at_end` skips failed local-part runs that have no `@`.
- **Handles and phones**: `handle_skip_end` skips out-of-range `@` runs; `phone_skip_end` skips digit runs over 14 digits.
- **Delicate words**: candidate words longer than 64 bytes stop in `text_look_scan_word`; each entry is checked by length and a 1-byte folded FNV-1a signature (`word_sigs`) before exact folded comparison. The Bloom filter, length mask, and second hash were removed.
- **Title exclusion**: 64-bit Rabin-Karp rolling hash window advances monotonically left to right, calling `memcmp` only on hash hits (without it, repeated found words under a long repeating title turn quadratic).
- **Offer check**: computed at most once per line containing a delicate word, caching the next line's link/contact result; `text_rules_scan_prices` is called at most once per `[line_start, next_line_end)` range when no link or contact is found.
- **Dash quote window**: `text_look_say` walks at most 18 code points left and 28 code points right, stopping at line breaks.
