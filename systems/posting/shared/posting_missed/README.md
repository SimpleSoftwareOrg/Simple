# posting_missed

Pure shared rule for `systems/posting`: how old a post may be and still be sent for the first time.

`editorial/schedule` asks it before a post becomes due, `channels/chan_sync` asks it again right before the post is
sent, so both use the same limit, the same default and the same comparison.

- `posting_missed_limit(stored)` returns the stored limit when it is 60 to 604800 seconds, else the default of 21600.
- `posting_missed_is_late(due, now, stored)` is true when the post is older than the limit. A post that is exactly as
  old as the limit is not late, and a post whose time has not come is never late.
- `posting_missed_last(due, stored)` is the last second at which the post is not late.
