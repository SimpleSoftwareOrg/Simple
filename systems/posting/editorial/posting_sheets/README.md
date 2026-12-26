# editorial.posting_sheets

The rows that the posts pages of the club show: the list of what waits, and one post. Values only: no state, no events, nothing sent.
`posting_view_visit_waiting` and `posting_view_visit_show` gather the same rows that Claude gets; this package writes fewer cells of them.

| Function | What it writes |
| --- | --- |
| `posting_sheets_fill_waiting` | the chosen rows of the waiting list, and how many follow |
| `posting_sheets_fill_planned` | the chosen rows of the posts that go out by themselves, and how many follow |
| `posting_sheets_fill_not_sent` | the chosen rows of the posts that were not sent, each with why and the way out, and how many follow |
| `posting_sheets_fill_post` | one post with its pictures, places, notes, and a sentence for each thing that could not be read |

## What is left out, and why

- The address of a place: in a private chat it holds the whole number of the chat. Where a post goes and who wrote it: a number of a person or a part
  of one. Notes may name the last four digits of a chat, as Claude does.
- Whether a post may be approved, what happens then, the number of the text, and the kind of the next step: nobody decides on these pages. The next step
  stands there in the words that Claude reads.
- What a service or a person said about a failure may hold the whole number of a chat or a mail address. When it has nine digits in a row, a
  telephone number that begins with a plus, or a mail address, the cell says "Refused by the channel. Ask Claude what the channel answered.", or, when it was not a
  refusal, that something is not shown here (`posting_sheets_told`). Only a whole word of 32 hexadecimal signs passes, as our own numbers are. A
  telephone number with spaces and without a plus is not found. The text of a post itself is never touched.
- The address of a picture; its name is there.
- `unread` is no number here. Each bit is a sentence in the list `unread`; a bit that this package does not know has a sentence too.

A cell that is on a page holds the same as the cell of the same name in `posting_columns`; the tests compare every one and name the ones left out, so a new
column of Claude turns them red until somebody decides about it.
