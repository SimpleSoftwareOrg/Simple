# answer_words

The words of an answer of the `posting` tool that need only the values in it: no state, no events, no clock. `posting_view`
reads the state, calls these functions and sends the reply.

| Function | What a person reads |
|---|---|
| `answer_words_period_head`, `answer_words_period_line` | the counts of `approve_period` and one line per post |
| `answer_words_approved` | no words: the post ids of the approved lines, in the order of the lines |
| `answer_words_desk` | that a desk cannot type a post, how many characters and the first field |
| `answer_words_edited`, `_scheduled`, `_cleared`, `_decided` | the one line after `edit`, `schedule`, `clear`, and `approve`, `reject` or `withdraw`; `_decided` leaves the line open for the plan |
| `answer_words_images`, `answer_words_cuts`, `answer_words_text` | in `show`: the picture names, the fields that were cut and why, the text |
| `answer_words_no_draft` | in `where`: why a channel has no draft |
