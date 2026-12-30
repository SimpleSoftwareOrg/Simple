# stands_now

Pure helper: writes one sentence saying what holds a planned post back, or nothing when nothing holds it or the post is not planned.
It asks `goes_out_as_things_stand` once and reuses the shared wait wording from `approval_words` (`WAITS`, `put_waits`, `put_new`, and
`approval_words_by_person`). It holds no state and depends on no module.

| Function | Purpose |
|---|---|
| `stands_now_key_unknown_words` | Returns the shared phrase `it is not known whether the key is there`. |
| `stands_now_answer_of` | Single path validating the request, deciding once via `goes_out_as_things_stand` and `goes_out_promise` (merging `goes_out_keys_gone(facts->held.alerts)`), and filling `stands_now_answer` (`promise`, `why`, `moment_utc`, `moment`, `words`, `overflow`). |
| `stands_now_read` | The same answer without the outcome, which the answer holds itself: `overflow`, else whether there are `words`. |
| `stands_now_promise_of` | Convenience wrapper returning `posting_when_promise` from `stands_now_answer_of`. |
| `stands_now_to_promise` | Copies a `stands_now_answer` into a `posting_when_promise`. |
| `stands_now_write_with` | Wrapper around `stands_now_answer_of` writing `prefix`, sentence, and `end` when there is one; returns `STANDS_NOW_NONE`, `STANDS_NOW_WRITTEN`, or `STANDS_NOW_NO_ROOM`. |
| `stands_now_write` | Wrapper around `stands_now_write_with` with no prefix or end. |
| `stands_now_put` | Wrapper around `stands_now_write_with` for `show` (`as things stand: <sentence>\n`), `where`, and `waiting` (` as_things_stand=<sentence>`). |

On `STANDS_NOW_NO_ROOM`, `buf->used` is rolled back to its entry value and `buf->overflow` remains `true`. An `overflow` already set on
entry returns `STANDS_NOW_NO_ROOM` without clearing it.

`GOES_OUT_NO_YES` produces nothing because `show` already names the lost approval on its `cannot go out:` or `online:` line.
`GOES_OUT_QUIET_DAY` produces a sentence because `show` has no quiet-day line of its own.

A post whose own message is already in the sending queue gets no sentence, except when a person has to act:
its channel was set to be worked by hand while it waited (`goes_out_is_handed_over`).
An open manual pack of an older text says so and names `manual_posted` or what `alerts` says; the fact comes from
`posting_out_has_open_pack`, one scan bounded by `POSTING_CONTENT_PUBS_CAP` (4096) with constant work per slot.
Search bounds: `stands_now_own_pub_exists` performs one linear scan bounded by `POSTING_BOOK_PUBS` (4096) with constant work per slot.
