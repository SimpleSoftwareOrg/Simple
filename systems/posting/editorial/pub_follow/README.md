# editorial.pub_follow

Pure live-post follow module for `systems/posting` subsystem `editorial` (scope 1).
It holds no writable static data, performs no I/O, reads no clock, allocates nothing, and calls no other module.
It owns the `editorial.pub_follow` selector and keeps bounded follow actions and publication marks per
`(pub_id, channel)`.

| Part | Content |
|---|---|
| module name | `editorial.pub_follow`; descriptor `pub_follow_module` |
| selector | `editorial.pub_follow` (`pub_follow_state`, 1,015,824 bytes) |
| handles | `editorial.pub_attention_needed`, `editorial.post_approved`, `editorial.post_withdrawn`,
  `editorial.pub_live`, `channels.ended`, `editorial.week_batch_released`, `editorial.clock.tick` |
| folds | `editorial.pub_follow_op`, `editorial.pub_follow_alert`, `editorial.pub_follow_closed`, `editorial.pub_live`,
  `editorial.pub_failed`, `editorial.pub_unknown`, `channels.started`, `channels.ended` |
| reads | `editorial.publications`, `editorial.posts`, `editorial.drafting`, `posting.content`,
  `editorial.pub_follow`, `editorial.rules`, `editorial.week_batch` |
| state | 4,096 actions (216 B each), 4,096 marks (32 B each), counts and `dropped` |
| scratch | `pub_follow_scratch` (8,872 B) for the draft made by `drafting_build` (text, pictures, hash) and one `editorial.edit_wanted` request |

## Reactions

- `editorial.pub_attention_needed` with `reason = EVENT_CHANGED` or `ADDRESS_CHANGED` and a live publication whose post is approved or
  scheduled emits `editorial.post_stale` for that revision and, when the drafted content hash differs,
  `editorial.edit_wanted` revision + 1 with the text of the route's form (or today's text without one) and the event's present start.
  If the draft cannot be built (no time zone rule, or name and date do not fit), only the stale is sent and nothing is edited.
- `editorial.post_approved` for revision > 1 with a live old publication finds the highest live old revision
  below it. With a non-empty `remote_id` within 128 B and the channel descriptor flag `CAN_EDIT` on an API
  channel it emits `editorial.pub_due` for the new publication key, `editorial.pub_follow_op` operation `EDIT`
  carrying the old remote id, and `channels.address` with the old live url. Otherwise it emits
  `editorial.pub_follow_alert` reason `CHANGED`.
  A publication whose deletion was asked is not such an old publication, whatever became of the deletion: it is not edited and nobody
  is asked again to remove it by hand. The new revision goes out as a new post. A refused deletion raises `FAILED`, a refused edit
  `CHANGE_REFUSED`, a deletion whose
  answer was lost keeps its own alert.
- Right before every edit and deletion `sent_place_holds` is asked. When the route names another place since the message went out, no
  call goes there: an approved edit gives `CHANGED`, a withdrawal `PLACE_MOVED`. A waiting operation that would be offered again is
  given up (`src/pub_follow_offer.c`): a deletion becomes `FAILED` by its `PLACE_MOVED` alert (`posting_ask` gives up one that waits on a
  channel that can no longer delete by `CANNOT_DELETE` in the same way), an edit by a
  `pub_failed_report`. One edit is given up in a step, because that report is large; the others get their alert at once and are given up
  when the channel has room again.
- Going back to a build before `PLACE_MOVED` and `CHANGE_REFUSED`: that build does not know the way from `failed` to `live`, so after a
  `resolve` "online" of a refused edit its `withdraw` deletes nothing. Do not go back once a real channel is on.
- `editorial.post_approved` for an edit waits while the weekly batch rule holds that channel week by another
  blocking draft; `editorial.week_batch_released` or a later `editorial.clock.tick` emits one pending edit at a time.
- `editorial.post_withdrawn` visits every live publication of the withdrawn post. When `CAN_DELETE` is set on an
  API channel and the old remote id is valid it emits `editorial.pub_follow_op` operation `DELETE`; otherwise it
  emits `editorial.pub_follow_alert` with `PERSON`, `REMOVED`, or `CANCELLED`. A deletion is asked once: a publication with a mark, with
  a `DELETE` action, or already left to a person by a withdrawal is passed over. An edit never stops the deletion, whatever became of it,
  and neither does the alert of a refused edit. When the publication holds no message id, the id of its edit is used.
- `editorial.pub_live` of a post that was withdrawn while its call ran is treated like a withdrawal of a live post: `DELETE`
  when the channel can, else the alert with the withdrawal's own reason. The message id comes from the event, because the book
  does not have it yet. A second report of a live publication asks for nothing. When an edit goes live after the withdrawal
  was left to a person, the alert is given again for the edited publication; when no deletion of the old publication is asked, runs or
  worked, the edited one is deleted.
- A `DELETE` that worked also closes the publication of the edit that had changed the same message, also when the edit's answer was
  lost.
- `editorial.pub_live` for an edit action emits `editorial.pub_follow_closed` reason `SUPERSEDED` for the old
  publication; `channels.ended` for a delete result `LIVE` emits `editorial.pub_follow_closed` reason `WITHDRAWN`,
  and `CONTENT_REFUSED` emits `editorial.pub_follow_alert` reason `FAILED` for a deletion, `CHANGE_REFUSED` for an edit. Neither is
  asked again by itself. `AUTH_REFUSED` changes nothing: the edit or
  delete stays queued in `chan_sync` and goes out after a person switches the channel on.
- `editorial.pub_live` on a desk channel for a post that went stale or got a newer revision, or whose event
  was cancelled, moved or removed meanwhile, emits `editorial.pub_follow_alert` (`src/pub_follow_late.c`): the desk
  submitted it before it heard of the change, so something is online. A follow record that already exists is not repeated.
- Folded follow operations allocate or update an action in `PENDING`, alert folds create a `MANUAL` action,
  `channels.started` moves matching actions to `IN_FLIGHT`, `pub_live`/`pub_failed`/`pub_unknown` update edit
  actions, and `channels.ended` sets `APPLIED`/`FAILED`/`UNKNOWN`/`WITHDRAWN` and writes sticky marks
  (`SUPERSEDED`/`WITHDRAWN`). `channels.ended(QUEUE_BUSY)` with a zero `pub_id`, no call and operation `EDIT` says that the
  channel queue has room again: the handler emits `editorial.pub_follow_op` again for the first 16 `PENDING` actions of that
  channel. The queue holds at most 15 of them, so at least one that was not taken is among them. `pub_follow_closed` clears an
  existing mark to its reason or keeps `SUPERSEDED`, and preserves a manual action's `MANUAL` status.

## What a person can still do

| Selector | True when |
|---|---|
| `pub_follow_deletion_refused` | the channel refused to delete this message, and nobody closed it |
| `pub_follow_may_ask_again` | the same, and it was not asked a second time yet (`asked_again`) |
| `pub_follow_deletion_waits` | the deletion is asked or runs |
| `pub_follow_deletion_lost` | the answer to the deletion was lost |
| `pub_follow_change_refused` | the channel refused this edit, and the message it should have changed was neither replaced nor asked to be deleted |

`pub_follow_open_refusal` and `pub_follow_open_loss` name the message when nothing else of the post is online. `withdraw` of
`posting_ask` emits `pub_follow_op` `DELETE` once more for a refused deletion; the fold then counts `asked_again`.

## Limits and failure cases

- Actions and marks are capped at 4,096 each; excess entries increment `dropped`.
- Stored open/closed marks are sticky: a mark with a non-zero state is never overwritten by a different mark;
  closed records keep `SUPERSEDED` over `WITHDRAWN`.
- Invalid operations, alerts, closed records, channel ids, revisions, reserved bytes, lengths, zero ids, or tail
  lengths are ignored without changing state.
- Out-of-range remote ids (over 128 B) or missing `CAN_EDIT`/`CAN_DELETE` flags fall back to alerts; unknown
  channel outcomes become `UNKNOWN` and are never retried.

`tests/pub_follow_late_test.c` covers a desk post that went live after it was withdrawn or changed,
`tests/pub_follow_withdraw_late_test.c` a withdrawn post on every kind of channel,
`tests/pub_follow_withdraw_edited_test.c` the deletion of a message that was edited.
