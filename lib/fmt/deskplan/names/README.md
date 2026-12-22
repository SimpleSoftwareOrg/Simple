# lib/fmt/deskplan/names

Rules for the visible names in a plan. It has no I/O, no allocation and no writable static data.
Depends on `//lib/base/core` and `//lib/fmt/jutf8`.

## Interface

- `desknames_valid(name, bad_at)`: tells whether a name may stand in a plan. `bad_at` gets the byte offset of the first
  refused character. An empty name is not valid. The caller limits the length.
- `desknames_same(left, right)`: tells whether two names look the same to a person. Check both with `desknames_valid` first.

## Refused in a name

- Broken UTF-8, control characters, the quote `"`, and characters that show as nothing or turn the reading direction.
- A space at either end, two spaces in a row, and every space that is not the ASCII one.
- Combining marks: U+0300..036F, U+1AB0..1AFF, U+1DC0..1DFF, U+20D0..20FF, U+FE20..FE2F.
- Letters that only imitate others: U+0251, U+0261, circled U+24B6..24E9, ligatures U+FB00..FB06, full-width U+FF21..FF3A and
  U+FF41..FF5A, mathematical U+1D400..1D7FF.
- One word with letters of two alphabets out of Latin, Greek, Cyrillic, Armenian and Cherokee. Any character that is no letter
  of these ends the word, so `PDF-файл` is valid.

## Equal names

Both names are folded before they are compared:

- Latin and Cyrillic letters go to lower case, Latin Extended-A, most of Extended-B and Extended Additional included.
- The Cyrillic letters `а в е к м н о р с т у х і ј ѕ һ` become the Latin ones they look like. `İ` and `ı` become `i`.
- Typographic apostrophes become `'`, dashes and the minus sign become `-`, runs of spaces become one space.

Greek, Armenian and Cherokee letters are compared as they are. A digit is never equal to a letter.
