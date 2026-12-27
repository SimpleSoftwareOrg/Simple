# post_known

Small read-only questions about one post, one publication or one alert answered from the books alone.
A helper: it emits no events, has no clock, no writable data and depends on no module. `../posting_facts` fills
one `post_known_books` struct and passes a pointer to it.

| File | Content |
|---|---|
| `post_known.h` | `post_known_books` and the public query functions |
| `src/post_known_lost.c` | unclear, double, typed-number, beside-new-post, halted-deletion, lost-change, rights and plan-reason helpers |
| `src/post_known_online.c` | online message, hidden event, withdrawal, mootness, kept/sent, unsent change, missing text and missed-limit helpers |
| `src/post_known_settle.c` | undecided/looked-for settlement, stop/wanted checks, failed-why words, sent/source/title/shown row checks |

Every loop scans at most `PUBLICATIONS_CAP` (4,096) via `publications_count` and stops on the first match.
Every function handles NULL pointers and unknown identifiers safely.
