# screentext: what stands in a piece of text

Pure. It answers what `lib/view/screendoc` asks about the words of a document, letter by letter.

| Function | Says |
|---|---|
| `screentext_letter_at`, `screentext_letters` | one letter at a place, with its code and whether nobody sees it; how many letters |
| `screentext_blank` | only spaces and ends of lines, also those of other alphabets |
| `screentext_has_hidden` | marks nobody sees, and signs without a shape of their own |
| `screentext_has_gap` | more than two empty lines in a row, or more than 12 lines |
| `screentext_folded` | letters, digits, dots and dashes of other alphabets as the plain ones they look like, into the caller's room |
| `screentext_has_address`, `screentext_has_telephone` | in folded text: a web or e-mail address; digits that look like a telephone number |

What counts, and what passes although it should not, stands in the README of `screendoc` ("What is refused"). Its tests hold the long lists of
cases; `screentext_test` has the edges of each function and `screentext_fuzz` raw bytes.
