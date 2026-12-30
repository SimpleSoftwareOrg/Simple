# posting_last_look

Pure shared rule for `systems/posting`: may a post that was handed over as due still leave now?

A call can wait in the queue of `lib/mod/outcall` after the post was handed over. In that time a person can switch the channel off
or make the day quiet, and the time of the post can pass. `posting_content` folds the settings into a `posting_last_look_book` and
asks `posting_last_look_why` right before a call leaves. `channels/chan_sync` asks the same question, so both decide the same.

- `POSTING_STAY_OFF`: the publish switch of the channel was switched off, or the channel was disabled. A channel of which nothing is known is
  not held.
- `POSTING_STAY_LATE`: the post is older than the late limit (`posting_missed`).
- `POSTING_STAY_QUIET`: the day of the post, or today, became a quiet day after the post was handed over. A day that was quiet before
  does not count: then a person wanted the post on that day.

`order` is a number that grows with every fact of the caller. It says which of two facts came first.
