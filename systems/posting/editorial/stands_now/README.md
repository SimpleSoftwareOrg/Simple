# stands_now

Pure helper: writes one sentence saying what holds a planned post back, or nothing when nothing holds it or the post is not planned.
It asks `goes_out_as_things_stand` once and reuses the shared wait wording from `approval_words` (`WAITS`, `put_waits`, `put_new`, and
`approval_words_by_person`). It holds no state and depends on no module.

| Function | Purpose |
|---|---|
| `stands_now_keys_gone` | The single place supplying `keys_gone`; returns `0` until editorial can read key state. |
| `stands_now_write_with` | Single path validating the request, deciding once, and writing `prefix`, sentence, and `end`; returns `STANDS_NOW_NONE`, `STANDS_NOW_WRITTEN`, or `STANDS_NOW_NO_ROOM`. |
| `stands_now_write` | Wrapper around `stands_now_write_with` with no prefix or end and caller-supplied `keys_gone`. |
| `stands_now_put` | Wrapper around `stands_now_write_with` for `show` (`as things stand: <sentence>\n`) or `where` (` as_things_stand=<sentence>`), using `stands_now_keys_gone()`. |
| `stands_now_put_schedule` | Wrapper around `stands_now_write_with` for `schedule` (` As things stand, <sentence>` or `As things stand, <sentence>`), skipping `GOES_OUT_BY_HAND`, `GOES_OUT_NO_PLACE`, and `GOES_OUT_QUIET_DAY`, and replacing the moment with `it goes out by itself at that time.` |

On `STANDS_NOW_NO_ROOM`, `buf->used` is rolled back to its entry value and `buf->overflow` remains `true`. An `overflow` already set on
entry returns `STANDS_NOW_NO_ROOM` without clearing it.

`GOES_OUT_NO_YES` produces nothing because `show` already names the lost approval on its `cannot go out:` or `online:` line.
`GOES_OUT_QUIET_DAY` produces a sentence because `show` has no quiet-day line of its own.

A post whose own message is already in the sending queue gets no sentence, except when a person has to act:
its channel was set to be worked by hand while it waited (`posting_out_is_handed`).
Search bounds: `stands_now_own_pub_exists` performs one linear scan bounded by `POSTING_BOOK_PUBS` (4096) with constant work per slot.
