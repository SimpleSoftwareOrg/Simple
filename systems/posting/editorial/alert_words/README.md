# alert_words

The words of an alert, and the numbers of the alert kinds. No state, no events, values only. `../posting_alerts` keeps the
alerts and includes this header, so a reader of alerts needs no second include.

| Function | Answer |
|---|---|
| `posting_alerts_kind_name` | the name in the row, for example `post_failed`; `unknown` for a number that is no kind |
| `posting_alerts_reason_text` | why, in plain words, by kind and reason |
| `posting_alerts_action` | the tool action that resolves it and the argument it needs |
| `posting_alerts_advice` | a longer sentence for the kinds that need one, else `NULL` |
| `posting_alerts_stop_action_text` | the step after a stopped desk run |
| `posting_alerts_stop_kind` | the kind a stopped channel is counted under |

An action that names a post becomes `review` with the publication when no post is known. A new kind needs a line in every table;
`tests/alert_words_test.c` checks that no kind is without a name, a reason and an action.

The reasons of a stopped channel and of a stopped desk run come from the catalogs of `channels` and `assist`, which a helper may not
read. This package has its own numbers; `../posting_alerts/src/posting_alerts_lines.c` asserts that they are the same.
