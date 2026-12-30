# When a publication was sent (`systems/posting/channels/chan_sends`)

The selector `channels.sends` keeps the time at which the first send of a publication began. The look after a lost answer
needs it: only a post made after that time can be ours.

| Part | Content |
|---|---|
| module | `channels.sends`; descriptor `chan_sends_module` |
| folds | `channels.started` with the operation `SEND` or `PUBLISH_STEP`; looks, edits, deletes and token calls do not count |
| state | `chan_sends_state`, 4,104 bytes, 128 rows of `pub_id`, start and order |
| emits | nothing |

`chan_sync` writes `channels.started` before the call goes out, so a crash in between leaves a start and never "not sent".
The rows come from the log alone. `rt.started` does not clear them, and an older log gives the same rows.

- `chan_sends_from(state, pub_id)`: the start less 300 s, or 0 when no start is known. The 300 s are for a clock of the far
  side that runs behind ours. With 0 the parsers answer `CHECK_UNSURE`, never `CHECK_ABSENT`.

A second send of the same `pub_id` keeps the first start: the answer to the first one may have been lost, and then its post is ours too.
A page that refuses the second one as a duplicate means just that post. A start that is not known takes
its place. When all rows are taken, the one written longest ago goes, by the
order of the log and not by the clock.

Test: `chan_sends_test`.
