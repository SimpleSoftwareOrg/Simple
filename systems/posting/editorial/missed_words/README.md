# missed_words

Stateless words for a post that missed its time, used by `editorial.posting_alerts` and `editorial.posting_view`.

- `missed_words_why` writes why it was not sent: its time came while the channel was worked by hand, the channel was switched off, had stopped after a failure, the server was not
  running, or only that it was too late, always with the limit.
- `missed_words_not_sent` writes the one line for the approved posts of a switched off channel.
- `missed_words_too_late` writes the one line for the approved posts that a switched off or disabled channel still holds and that are too late by now.
- `missed_words_over` answers what stands in place of a step when the event has begun or is over, else `NULL`.
