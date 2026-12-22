# lib/fmt/deskplan/names

Rules for the visible names in a plan and on a page. `lib/fmt/deskplan` and `lib/fmt/pagetree` both use them, so there is
one rule. It has no I/O, no allocation and no writable static data.
Depends on `//lib/base/core` and `//lib/fmt/jutf8`.

## Interface

- `desknames_valid(name, bad_at)`: tells whether a name may stand in a plan. `bad_at` gets the byte offset of the first
  refused character. An empty name is not valid. The caller limits the length.
- `desknames_same(left, right)`: tells whether two names look the same to a person. Works for any text, also from a page.
- `desknames_next(reader)`: gives the folded letters of a text one by one, then `DESKNAMES_END`. Start with position 0 and
  `started` false. `desknames_same` compares what it gives.
- `desknames_hides(name)`: tells whether a name holds a character that shows as nothing, turns the reading direction, or
  breaks the line.
- `desknames_mixes(name)`: tells whether one word of a name has letters of two alphabets.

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
- The apostrophes U+02BC, U+2018, U+2019, U+201B, U+2032, U+FF07, U+0060 and U+00B4 become `'`.
- Dashes and the minus sign become `-`.
- Every kind of space becomes the ASCII one, a run of spaces becomes one, and spaces at both ends go.
- Characters that show as nothing go: control characters, the hidden ones of `lib/fmt/jutf8`, U+034F, U+115F, U+1160, U+17B4,
  U+17B5, U+180B..180F, U+3164, U+FE00..FE0F, U+FFA0 and U+E0100..E01EF.

Greek, Armenian and Cherokee letters are compared as they are. A digit is never equal to a letter.
