# post_known

Small read-only questions about one post, one publication or one alert answered from the books alone.
A helper: it emits no events, has no clock, no writable data and depends on no module. `../posting_facts` fills
one `post_known_books` struct and passes a pointer to it.

| File | Content |
|---|---|
| `post_known.h` | `post_known_books` and the public query functions |
| `src/post_known_alert_row.c` | what an alert row can say from the books: the live case and action, left, week and typed-number reasons, a waiting deletion |
| `src/post_known_leaving.c` | held deletion, edit and send, a stopped channel and why a message waits or was not sent |
| `src/post_known_lost.c` | unclear, double, typed-number, beside-new-post, halted-deletion, lost-change, rights and plan-reason helpers |
| `src/post_known_message.c` | the message of a post: past or still live, follow-ups, what differs, a moved or missing destination, rule refusals, quiet days that hold it, the seen row |
| `src/post_known_online.c` | online message, hidden event, withdrawal, mootness, kept/sent, unsent change, missing text and missed-limit helpers |
| `src/post_known_rows.c` | event start, rank and phase of a post, missed plan, own publication and the line of a post that was not sent |
| `src/post_known_settle.c` | undecided/looked-for settlement, stop/wanted checks, failed-why words, sent/source/title/shown row checks |
| `src/post_known_unsent.c` | refused and failed sends and changes: too long, the step, the row and `show` |

Moved here from `posting_facts`, needing only the books: the files `alert_row`, `leaving`, `message`, `rows` and `unsent`.

Every loop scans at most `PUBLICATIONS_CAP` (4,096) via `publications_count` and stops on the first match. A loop that asks for one post
uses `publications_next_of`, which compares the first eight bytes of the post id before the rest.
Every function handles NULL pointers and unknown identifiers safely.
