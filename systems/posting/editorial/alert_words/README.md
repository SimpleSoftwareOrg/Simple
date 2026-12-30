# alert_words

The words of an alert, and the numbers of the alert kinds. No state, no events, values only. `../posting_alerts` keeps the
alerts and includes this header, so a reader of alerts needs no second include.

| Function | Answer |
|---|---|
| `posting_alerts_severity` | for information, or for a person |
| `posting_alerts_ends_with_event` | whether the kind means nothing once the event is over |
| `posting_alerts_closes_with` | whether the end of the post, of the publication or of the channel's stop closes it |
| `posting_alerts_kind_name` | the name in the row, for example `post_failed`; `unknown` for a number that is no kind |
| `posting_alerts_reason_text` | why, in plain words, by kind and reason |
| `posting_alerts_action` | the tool action that resolves it and the argument it needs |
| `posting_alerts_step_of` | the step enum for a kind, reason and whether a post is known |
| `posting_alerts_step_name` | the action word for a `posting_alert_step` |
| `posting_alerts_step_tool` | the settling `POSTING_TOOL_*` for a step, `POSTING_ALERT_TOOL_OWNER`, or `POSTING_ALERT_TOOL_NONE` |
| `posting_alerts_advice` | a longer sentence for the kinds that need one, else `NULL` |
| `posting_alerts_stays_while_online` | true when the news that the message is online is no answer: it has to be removed or changed, or its deletion got no answer |
| `posting_alerts_leads_to_text` | true when the step of this alert ends in a new text, approval or time: `resolve` goes first while the answer to a send or to a change is lost |
| `posting_alerts_stop_action_text` | the step after a stopped desk run |
| `posting_alerts_stop_kind` | the kind a stopped channel is counted under |

An action that names a post becomes `review` with the publication when no post is known. A new kind is its number
in `alert_words.h` and one row of `KINDS`: name, reason, action with its argument, severity, what closes it and the advice.
`tests/alert_words_test.c` checks that no kind is without a name, a reason and an action.

The reasons of a stopped channel and of a stopped desk run come from the catalogs of `channels` and `assist`, which a helper may not
read. This package has its own numbers; `../posting_alerts/src/posting_alerts_fold_channels.c` and `_fold_assist.c` assert that they are the same.
