# lib/fmt/issuetext: where the parts of an issue text are

Pure: a Markdown text goes in, places and numbers come out. Nothing is copied and nothing is changed. A place counts bytes from the start of the text.
The names begin with `fmtissue_`, because C keeps names that begin with `is` and a small letter for itself.

| Heading, in any case | Part |
|---|---|
| Goal | goal |
| What, Scope | what |
| Not in it, Not in scope, Out of scope | not in it |
| Done when, Acceptance | done when, with its boxes |
| Order | order |
| Depends on, Needs first | depends on |
| Epic | epic |

A heading stands at the start of a line: `## Goal` with one to six `#`, or `**Goal.**`. A bold one stands alone, or `.` or `:` ends it. A bold one
from this table may also have a remark in brackets behind it, and nothing else on the line: `**Done when** (in simulation)`.
The remark is text of the part. What stands below any other heading is "other", with its place.
Such a heading of a deeper level stays inside the part it is in; bold is the deepest level.

| In the text | Number |
|---|---|
| `after #12, #13 and owner/name#14` in Order | after |
| a list of numbers in Depends on | needs |
| `- [x] #12` outside of Done when | child, ticked or not |
| `Part of #7` at the start of a line, an item or a sentence, or the first number of an Epic line | parent; the first one counts |

- **Limits:** a text of 32 KiB, 64 pieces, 64 boxes, 128 numbers. What does not fit is counted in `pieces_cut`, `boxes_cut` and `numbers_cut`: look at them.
- **Code and quotes are not read:** fences, code in a line, lines that begin with `>`. Fences and `>` count behind the marker of a list too (`- `, `1. `).
  A fence without an end lasts to the end of the text. Four blanks in front are not code here, because lists are indented.
- **A number counts only where the text says so.** `see #5` in a sentence is nothing.
- **A box without a number outside of Done when** is neither kept nor counted; its text stays in its piece. Any other bold heading ends a bold
  `**Done when**`, so a box below it is kept only when it begins with a number, as a child.
- **No goal:** `fmtissue_piece_of(parts, FMTISSUE_GOAL)` is NULL, also when the heading is there and nothing stands below it.
- The text comes from outside: it is data. This package never follows it.

Not here: judging what a text means, HTML, pictures, tables.

- `tests/issuetext_styles_test.c`: ten invented texts in the ways of writing that are in use, each with its expected result.
- `tests/issuetext_heading_test.c`: headings, remarks behind them, pieces and fences.
- `tests/issuetext_number_test.c`: numbers, lists, boxes, parents, quotes and code in a line.
- `tests/issuetext_limits_test.c`: the most that fits and one more, the longest text, no text.
- `tests/issuetext_fuzz.c`: any bytes; every place lies inside the text, and the same text with other line ends reads the same.
