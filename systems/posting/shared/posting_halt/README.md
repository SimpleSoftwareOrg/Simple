# posting_halt

The words for a stopped channel, and the step that puts it right. `posting_status`, the switch tool, the alerts, `waiting`
and `show` all take them from here, so they always say the same. No state, no events, no dependencies.

`posting_halt_word(reason, http_status)` and `posting_halt_step(reason, http_status)` take the reason of `channels.alert`
(1 to 3) and the platform's HTTP status of that answer (0: none).

| Reason | Status | Word | Step |
|---:|---|---|---|
| 1 | 403 | no right to post there | give the bot or the account the right to post |
| 1 | 400 | the key, the channel's number or the right to post was refused | check all three |
| 1 | any other | the key is wrong or has expired | put the right key in place |
| 2 | any | not configured | put the key in place |
| 3 | any | repeated failure | look at the last failure |

400 stays open on purpose: Telegram answers it for an unknown channel and for a missing right, others for an expired key.
Any other reason gives `none` and an empty step.

`posting_halt_bot(reason, is_test)` names the key of the test bot, for reasons 1 and 2 of a channel that posts with it; else it is empty.

`posting_halt_next_of(reason, is_switched_on)` is the one place that decides what follows when the missing key comes: a person has to act,
the channel goes on by itself, or it stays off because a person switched it off. `posting_halt_next_words` says it. `alerts`, `waiting`,
`posting_status` and the look behind the club's card of the keys all ask here.
