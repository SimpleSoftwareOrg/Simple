# lib/fmt/worknote

What an agent did, why, what it did not take, and at most three claims from sources. The agent writes the note as the file `note.json`
beside its result. This package reads that file, checks the limits, looks up a quote in its source and writes the note as plain text.
Pure: no files, no state, no memory of its own.

- `worknote_read` reads one JSON object of at most 8,192 bytes and four levels into a `worknote` of the caller (6,588 bytes, static
  memory; the reader is 1,256 bytes). Names may come in any order. A name it does not know is skipped with all that is in it.
- A text that is too long is refused, never cut. A refusal is a fault and the field it was found in; after it the note is empty.
- `worknote_quote_at` says whether a quote stands in a source, and where.
- `worknote_ask` gives the six lines a brief needs so that an agent writes such a note. The example in them is a note this package reads.
- `worknote_write` writes the note as plain text. A note that `worknote_read` gave always fits into `WORKNOTE_TEXT_MOST` (8,704) bytes of room.

| Name | Holds | Needed |
|---|---|---|
| `what`, `why` | a text of 1 to 1,000 bytes | yes |
| `rejected` | up to 6 texts of 1 to 300 bytes | no |
| `claims` | up to 3 objects with the four names below | no |
| `says`, `quote` | a text of 1 to 300 bytes | yes |
| `source` | 64 hex digits (the digest of a stored text), or `folder/file@commit` with 7 to 64 hex digits; the letters a to f are small; at most 300 bytes | yes |
| `place` | the byte where the quote begins, 0 to 4,294,967,295 | no, then 0 |

A text is UTF-8. Line ends are allowed; tabs, other control signs and signs that show as nothing or turn the direction are refused.
A text of blanks only counts as missing. A name that stands twice in one object is refused.

## Quotes

- A run of blanks, tabs and line ends counts as one blank, in the source and in the quote. Blanks around the quote do not count.
  Nothing else is forgiven: another word, a big letter or a missing comma is another text.
- The quote does not begin or end inside a word: `and dog` does not stand in `and dogs`. Only the letters a to z and A to Z, digits and `_`
  are looked at for this. A quote cut inside a word of other letters, like Cyrillic ones, is still found.
- A quote with fewer than 12 letters or digits proves nothing and is never found. Letters outside ASCII count too. Punctuation, dashes,
  arrows, lines of a box, bullets and emoji do not, and neither does broken UTF-8. This goes by ranges of signs (`no_letters` in
  `src/worknote_quote.c`), so it is not exact: a few letters and digits in them, like `µ` and `²`, do not count, and some signs of other
  scripts that are no letters, like the Arabic comma, do.
- `WORKNOTE_THERE`: it stands at the given place. `WORKNOTE_ELSEWHERE`: it does not, but it stands at the place in the answer, the first one.
- The time grows with the length of the source plus that of the quote. The search compares sign by sign only where its running number
  and both edges fit. A source made to deceive that number can cost more, up to source times quote steps.

**A true quote does not make the claim true.** This package looks only whether the words stand in the source. Whether the claim follows
from them is judged by a reader. It does not fetch the source either: the caller hands it in.

## Plain text

Each part is a heading on a line of its own: `What`, `Why`, `Rejected`, `Claim`, `Quote`, `Source`, `Place`. Every line of the text below
it begins with one blank, so a text can never look like a heading, and the note can be read back without loss.
