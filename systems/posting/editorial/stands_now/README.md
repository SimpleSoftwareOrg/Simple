# stands_now

Pure helper: writes one sentence saying what holds a planned post back, or nothing when nothing holds it or the post is not planned.
It asks `goes_out_as_things_stand` and reuses the shared wait wording from `approval_words` (`WAITS`, `put_waits`, `put_new`, and the
manual-channel sentence). It holds no state and depends on no module.

| Function | Purpose |
|---|---|
| `stands_now_keys_gone` | The single place supplying `keys_gone`; returns `0` until editorial can read key state. |
| `stands_now_write` | Writes the bare sentence for one post into `buf`, returning true when a sentence was written. |
| `stands_now_put` | Formats `as things stand: <sentence>\n` for `show` or ` as_things_stand=<sentence>` for `where`, using `stands_now_keys_gone()`. |
| `stands_now_put_schedule` | Appends ` As things stand, <sentence>` for `schedule`, skipping `GOES_OUT_BY_HAND`, `GOES_OUT_NO_PLACE`, and `GOES_OUT_QUIET_DAY`, and replacing the moment with `it goes out by itself at that time.` |

`GOES_OUT_NO_YES` produces nothing because `show` already names the lost approval on its `cannot go out:` or `online:` line.
`GOES_OUT_QUIET_DAY` produces a sentence because `show` has no quiet-day line of its own.

Search bounds: `own_pub_exists` performs one linear scan bounded by `POSTING_BOOK_PUBS` (4096) with constant work per slot.
