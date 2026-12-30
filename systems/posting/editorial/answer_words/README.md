# answer_words

The words of an answer of the `posting` tool that need only the values in it: no state, no events, no clock. `posting_view`
reads the state, calls these functions and sends the reply; `posting_ask` writes the lines of `approve_period` with them.

| Function | What a person reads |
|---|---|
| `answer_words_period_head`, `answer_words_period_line` | the counts of `approve_period` and one line per post |
| `answer_words_put_item` | no words: writes the line that `answer_words_period_line` reads, into the answer of `approve_period` |
| `answer_words_approved` | no words: the post ids of the approved lines, in the order of the lines |
| `answer_words_reason` | the sentence of a refusal reason; a number without a sentence is named: "Refused: unknown reason 64." |
| `answer_words_desk` | that a desk cannot type a post, how many characters and the first field |
| `answer_words_edited`, `_scheduled`, `_cleared`, `_decided` | the one line after `edit`, `schedule`, `clear`, and `approve`, `reject` or `withdraw`; `_decided` leaves the line open for the plan |
| `answer_words_images`, `answer_words_cuts`, `answer_words_text` | in `show`: the picture names, the fields that were cut and why, the text |
| `answer_words_no_draft` | in `where`: why a channel has no draft |
| `answer_words_kept`, `answer_words_cause`, `answer_words_facts`, `answer_words_choose` | in `show`: that an edited text was kept, which facts of the event changed, and the choices |
| `answer_words_new_time`, `answer_words_new_text`, `answer_words_no_new_text` | in `show`: the edited text with the new time, and the text the system would write, every line marked with `\| ` |
| `answer_words_drafts_soon` | in `waiting` and `waiting_all`: how many drafts the next seconds write |
| `answer_words_drafts_later` | in `waiting_all`: how many events wait for the planning window |

`answer_words_new_time` and `answer_words_new_text` leave the asked room free. A text that does not fit is named as too long, never cut.
