# alert_book

The table of open alerts: its records, its links from publications and desk jobs to posts, and how it is read and changed. A helper: no
events, no clock, no writable data. `../posting_alerts` keeps one `posting_alerts_state` as its selector and folds the log into it.

- `alert_book.h`: the state, the records and the readers. `posting_alerts.h` includes it, so a view needs no second include.
- `alert_book_write.h`: raise, close and link. Only the folds of `posting_alerts` use it.

| File | Content |
|---|---|
| `src/alert_book_records.c` | raise, close, the drop policy of a full table (finished records first), subjects of channels and desk stops |
| `src/alert_book_links.c` | the ring of 1,024 links; the link of a publication keeps from which facts of the event its text was written |
| `src/alert_book_read.c` | the open alert of a post by kind, the site and the switch of a channel, the counts |
| `src/alert_book_needs.c` | the desk stops that wait for a person, oldest first |
| `src/alert_book_not_sent.c` | the posts that were not sent because the channel was off, as one line for each channel |

What closes a kind and how severe it is stands in its row in `../alert_words`. The tests are those of `../posting_alerts`.
