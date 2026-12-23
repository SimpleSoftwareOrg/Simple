# sent_words

Pure helper: which start and which title does the message online still name, and which ones does the event have now? It holds no state and
emits nothing. The values as sent come from the row of the publication in `posting_book` (`sent`), the others from the calendar.

| Function | Answer |
|---|---|
| `sent_words_read` | The title and start of the event now, the start that was sent, and whether the title changed since. Both starts are in the local time of the calendar's zone, in UTC when no zone is set |
| `sent_words_is_known` | true when the start that was sent is known |
| `sent_words_differ` | true when the start that was sent is known and the start or the title is another one now |
| `sent_words_put_event` | `"<title>" that starts on <start>`, as the event is now, after the words of the caller |
| `sent_words_put_old` | `; the post still names <start> as its start`, and that it names the earlier title; nothing when nothing differs |

One rule for every sentence: where a person has to FIND a post, it names the start that was sent; where a person has to CORRECT it, it names the
start and the title of now. A value the log cannot give (`known`) is not told, and never replaced by the one of now.

The earlier title itself is not told: only its hash is kept.

Used by `resolve_words` (through `posting_ask`) and by the alerts of `posting_facts`.
