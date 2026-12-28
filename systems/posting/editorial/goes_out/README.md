# goes_out

Pure helper: will a planned post go out as things stand now, and if not, why. It asks the conditions the sender asks, in its order; the first
one that holds is the answer. It holds no state. It is meant for the pages of the posts and for `show`, so that both say the same.

| Function | Purpose |
|---|---|
| `goes_out_as_things_stand` | The answer for one planned post. The caller gives its time, and `is_quiet` when it knows that the day was made quiet. A pause of the channel counts only when it is not over at that time: `GOES_OUT_LATER` when the post is still sent after it, `GOES_OUT_PAUSED` when the pause ends after the limit for late posts or after the start of the event. |
| `goes_out_is_change` | Whether a call for this post would change a message that is online already, on a channel that can do it, not by a person. Such a change goes by itself without a time of its own. |
| `goes_out_approval_is_stale` | Whether the approval of the post no longer covers the present text, from the approval's own cause, and whether the post is a change of a live message. |
| `goes_out_pause_end` | When the pause ends that holds the post at its time, 0 when none does. |
| `goes_out_text_fits` | Whether the request builder of the service takes this text. A test in `systems/posting/system` compares it with each builder at the limit and one over. |
| `goes_out_key_of` | Whether the key needed for a channel is unknown, there, missing, or not needed (the channel is not posted to through an API). A service other than Telegram is always unknown: no key book holds its keys. A test-account channel asks the test key, any other the live key. |
| `goes_out_keys_gone` | Builds `keys_gone` from `posting_alerts_state`; only `missing` sets a bit, and the staff bot key is never included. |
| `goes_out_when_open` | The same answer as if the channel ran: without its switch, its settings, a stop, a pause and its key. Whoever says that something goes out once the channel runs again asks this first. |
| `goes_out_promise` | What a reader may be told for a planned post, combining `goes_out_as_things_stand` and `goes_out_key_of`. |
| `goes_out_key_bit` | The bit of `keys_gone` for a key number of `posting_keys`. |
| `goes_out_words` | The answer in words. |

`GOES_OUT_NOT_ALLOWED`: a word or a price was forbidden after the yes. The post loses its yes at the next tick; until then only this says it.
`refuses` asks it, with `rules` (`rules_refuse_text` and the state of `editorial.rules`); it may be `NULL`, then this is not asked.
`GOES_OUT_HANDED_OVER`: the sending waited when its channel was set to be worked by hand, or an older text of the post still has an open
manual pack. The next tick takes it out of the queue and tells a person, also when the channel is back at its API before that, so nothing
promises that it goes out; `show` names `manual_posted`, or says to do what `alerts` says.
`GOES_OUT_BY_HAND` and `GOES_OUT_AT_THE_DESK` are no faults: Simple does not send such a post, somebody has to.

## Promise to the reader

Pages and answers must ask `goes_out_promise` and never combine `goes_out_as_things_stand` and `goes_out_key_of` themselves. `GOES_OUT_SAY_GOES`
means it goes out by itself (or later, after a pause) and its key is there or not needed; `GOES_OUT_SAY_PLANNED` means nothing speaks against it
but the key is unknown ("Planned for", never "Goes out"); `GOES_OUT_SAY_NOT` means a reason applies (from `goes_out_as_things_stand` or a missing key).

| `goes_out_why` | `UNKNOWN` | `THERE` | `MISSING` | `NOT_NEEDED` |
|---|---|---|---|---|
| `GOES_OUT_BY_ITSELF` | `PLANNED` | `GOES` | `NOT` | `GOES` |
| `GOES_OUT_LATER` | `PLANNED` | `GOES` | `NOT` | `GOES` |
| `GOES_OUT_HANDED_OVER` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_DISABLED` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_OFF` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_STOPPED` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_NO_PLACE` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_OLD_ONLINE` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_QUIET_DAY` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_PAUSED` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_NO_YES` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_TOO_LONG` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_NO_KEY` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_BY_HAND` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_AT_THE_DESK` | `NOT` | `NOT` | `NOT` | `NOT` |
| `GOES_OUT_NOT_ALLOWED` | `NOT` | `NOT` | `NOT` | `NOT` |

Not asked, because it needs the call itself: an address or a picture that the service refuses, too many hashtags, a key that is there but wrong
and was not tried yet.

The key book (`posting_keys`) holds the keys of the Telegram bots only. For a channel of another service `goes_out_as_things_stand` can be
`GOES_OUT_BY_ITSELF` although its key is missing; `goes_out_promise` then says `GOES_OUT_SAY_PLANNED`, because nothing here knows of that key.
