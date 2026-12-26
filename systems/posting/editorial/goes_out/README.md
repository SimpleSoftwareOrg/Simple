# goes_out

Pure helper: will a planned post go out as things stand now, and if not, why. It asks the conditions the sender asks, in its order; the first
one that holds is the answer. It holds no state. It is meant for the pages of the posts and for `show`, so that both say the same.

| Function | Purpose |
|---|---|
| `goes_out_as_things_stand` | The answer for one planned post. The caller gives its time, and `is_quiet` when it knows that the day was made quiet. A pause of the channel counts only when it is not over at that time: `GOES_OUT_LATER` when the post is still sent after it, `GOES_OUT_PAUSED` when the pause ends after the limit for late posts or after the start of the event. |
| `goes_out_pause_end` | When the pause ends that holds the post at its time, 0 when none does. |
| `goes_out_text_fits` | Whether the request builder of the service takes this text. A test in `systems/posting/system` compares it with each builder at the limit and one over. |
| `goes_out_key_bit` | The bit of `keys_gone` for a key number of `posting_keys`. The caller reads the keys, because their book is a module. |
| `goes_out_words` | The answer in words. |

`GOES_OUT_BY_HAND` and `GOES_OUT_AT_THE_DESK` are no faults: Simple does not send such a post, somebody has to.

Not asked, because it needs the call itself: an address or a picture that the service refuses, too many hashtags, a key that is there but wrong
and was not tried yet.

Not known either: a missing key of any service but Telegram. The key book (`posting_keys`) holds the keys of the Telegram bots only, so for a channel
of another service the answer can be `GOES_OUT_BY_ITSELF` although its key is missing.
