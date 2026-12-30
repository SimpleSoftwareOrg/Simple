# editorial.pub_follow

Pure live-post follow module for `systems/posting` subsystem `editorial` (scope 1).
It holds no writable static data, performs no I/O, reads no clock, allocates nothing, and calls no other module.
Its state and the questions about that alone are in the helper `../pub_follow_book`.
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
  `editorial.pub_follow` |
| state | 4,096 actions (216 B each), 4,096 marks (32 B each), counts and `dropped` |
| scratch | `pub_follow_scratch` (8,872 B) for the draft made by `drafting_build` (text, pictures, hash) and one `editorial.edit_wanted` request |

## Reactions

- `editorial.pub_attention_needed` with `reason = EVENT_CHANGED` or `ADDRESS_CHANGED` and a live publication whose post is approved or
  scheduled emits `editorial.post_stale` for that revision and, when the drafted content hash differs,
  `editorial.edit_wanted` revision + 1 with the text of the route's form (or today's text without one) and the event's present start.
  If the draft cannot be built (no time zone rule, or name and date do not fit), only the stale is sent and nothing is edited.
  A post whose text a person wrote gets no machine text either. `show` of `posting_view` puts both texts side by side.
  A post that is stale already gets only the new revision: its event changed while the answer to the send was missing.
- `editorial.post_approved` for revision > 1 with a live old publication finds the highest live old revision
  below it. With a non-empty `remote_id` within 128 B and the channel descriptor flag `CAN_EDIT` on an API
  channel it emits `editorial.pub_due` for the new publication key, `editorial.pub_follow_op` operation `EDIT`
  carrying the old remote id, and `channels.address` with the old live url. Otherwise it emits
  `editorial.pub_follow_alert` reason `CHANGED`.
  A publication whose deletion was asked is not such an old publication, whatever became of the deletion: it is not edited and nobody
  is asked again to remove it by hand. The new revision goes out as a new post. A refused deletion raises `FAILED`, a refused edit
  `CHANGE_REFUSED`, a deletion whose
  answer was lost keeps its own alert.
- `pub_follow_deletion_hold` is the one rule for every deletion, here and in `posting_ask`: Simple deletes a message only when no person
  typed its number, the channel can delete, and the route still names the place it went to. The answer names the first of the three that
  does not hold. `pub_follow_change_hold` is the same rule for every change, asked in the order channel, number, place, because a channel
  that cannot change anything gets a new post. Before the three it asks who posted the message: one that a person posted by hand is changed by
  nobody but a person (`PUB_FOLLOW_HOLD_POSTED`), also after the channel went back to the API.
  `pub_follow_send_hold` is that rule for a change that is not asked for yet; a message without a number of its own cannot be changed. The sheet
  asks it only when the approval says `edits_live`: for any other post the answer means nothing.
- `pub_follow_step_of` (`src/pub_follow_step.c`) says what one `withdraw` does with one publication: ask, wait, tell a person, or nothing. It
  never closes one: `withdraw` is a wish, not proof that the message is gone. `posting_ask` carries it out.
- `pub_follow_left_*` (`src/pub_follow_left.c`) answer the questions of `posting_ask` about one message that is still on its channel: does it
  stand beside its newer text, does it wait for a person's hand, was the change to it refused, is its number unknown, and would a
  `withdraw` take down an approved or newer text instead. `pub_follow_left_by_word`: Simple cannot prove that this message is gone, so only
  a person's `resolve` `not_online` closes it. `pub_follow_left_only_a_hand`: a new text waits that was never handed over, and Simple can neither
  change nor delete the message (channel or place, not a typed number), so `resolve` `not_online` closes it too, without a `withdraw` before it. `pub_follow_left_why_clear` says why nothing is to be settled.
  `src/pub_follow_left_words.c` puts the answers together from the sentences of `../resolve_words`.
- Right before every edit and deletion `sent_place_holds` is asked. When the route names another place since the message went out, no
  call goes there: an approved edit gives `CHANGED`, a withdrawal `PLACE_MOVED`. A waiting operation is asked for by the same two rules when it
  would be offered again (`src/pub_follow_offer.c`), and given up when one does not hold: a deletion becomes `FAILED` by its `CANNOT_DELETE`,
  `PERSON` or `PLACE_MOVED` alert (`posting_ask` gives up a waiting one in the same way), an edit by a `pub_failed_report` and an alert.
  An edit of a post that was withdrawn, was rejected, lost its approval or has a newer revision, and one that still waits when the event is over
  (`pub_follow_text_is_late`; it is not asked for anew either), ends without an alert of its own: the post
  itself says what to do. One edit is given up in a step, because that report is large; the others get their alert at once and are given up
  when the channel has room again.
- A call that already waited in `chan_sync` is asked for once more when it would leave: the right by `chan_sync`, the place and the approval by
  the codec of the service. It ends unsent, and the alert says `CANNOT_DELETE`, `PLACE_MOVED` or `CHANGED`, not that the channel refused it.
  An edit that nobody wants any more ends without an alert. A refusal that comes after the deletion was left to a person or closed changes nothing.
- On a channel worked by hand no operation is asked for: `pub_follow_change_hold` answers `PUB_FOLLOW_HOLD_HAND` for a post that went out by API. A
  waiting edit gives `CHANGE_REFUSED`, a deletion `CANNOT_DELETE`. `pub_follow_left_unsent` finds a post that was due when the channel was switched:
  a person posts it and says so with `resolve`.
- Going back to a build before `PUB_FOLLOW_HOLD_HAND`: that build ignores the `pub_live` of a post that a person put up in place of Simple and
  shows it as failed, and it sends again for a channel that was set by hand with `posting_channel_set` alone.
- Going back to a build before `PLACE_MOVED` and `CHANGE_REFUSED`: that build does not know the way from `failed` to `live`, so after a
  `resolve` "online" of a refused edit its `withdraw` deletes nothing. Do not go back once a real channel is on.
- `editorial.post_approved` for an edit asks for the edit at once; the weekly batch rule never holds it (`../week_batch`).
  `editorial.week_batch_released` only asks for a tick (`editorial.clock.wake`, one second), for an edit that an older build held.
  The next `editorial.clock.tick` checks everything anew and emits one pending edit, also for an old
  post that a person was told about because it is online after all, as long as the new text was never sent as a post of its own. While
  another edit waits it asks for one more tick, unless the actions are full. The first tick after a start does the same, so a restart
  between the two loses nothing.
- **One message has one live publication** (`src/pub_follow_quick.c`). A correction can be approved while an earlier one is still on its way;
  both then change the same old publication. When the earlier one lands, every newer `EDIT` action of that post and channel that still
  names the same old publication names the one that landed instead, so each landing closes exactly the one before it. When a correction is
  found online after a newer one was applied (or its deletion was asked), `pub_follow_closed` `SUPERSEDED` names the late one itself. An
  answer with the number of another message changes neither.
- **A lost correction ends with its message** (`src/pub_follow_lost.c`). `pub_follow_lost_is_moot` is true for an unclear publication that has
  a `WITHDRAWN` mark, whose `EDIT` action names an old publication with one, or whose message (by its number) went with a later
  correction. Nobody has to answer for it any more: the lists, `show`, `where` and `resolve` ask `pub_follow_is_unclear`. The publication itself keeps its state, because nobody learned how the call ended.
- `editorial.post_withdrawn` visits every live publication of the withdrawn post. When `CAN_DELETE` is set on an
  API channel and the old remote id is valid it emits `editorial.pub_follow_op` operation `DELETE`; otherwise it
  emits `editorial.pub_follow_alert` with `PERSON`, `REMOVED`, or `CANCELLED`. A deletion is asked once: a publication with a mark, with
  a `DELETE` action, or already left to a person by a withdrawal is not asked again. When such a message still waits for a person (no
  mark; the deletion failed, was given up or was never possible), every further withdrawal emits its alert again: the withdrawal closes
  the alerts of the post, and nothing else would name the message that is still online. A lost or running deletion is passed over. An edit never stops the deletion, whatever became of it,
  and neither does the alert of a refused edit. When the publication holds no message id, the id of its edit is used.
- **A message whose number a person typed is neither changed nor deleted** (`pub_follow_number_is_typed`): Simple did not look whether the
  number is right, and it may be a message of somebody else. An approved change becomes a refused one without a call: `pub_due`,
  `pub_failed_report` `CONTENT_REFUSED` and `pub_follow_alert` `CHANGE_REFUSED` with the new revision. The fold of that alert notes the
  failed `EDIT` when there is none, so `resolve` "online" closes it as corrected by hand. For a deletion the alert goes out as on a channel that cannot delete, also for every later edit of that message. The mark of
  the publication itself decides (`is_number_typed`, written by `publications` where it stores the number), never a comparison of numbers
  here and never who spoke last. A change that has no number yet, such as a refused one, asks the message that it changes: the newest earlier
  live publication of the post on that channel, passing over changes without a number. A number that comes with `editorial.pub_live` for a
  withdrawn post is judged by the same rule (`publications_typed_by`) before the deletion is asked.
  `pub_follow_typed_number` gives `posting_ask` and `posting_facts` the number of such a message that is still online, or nothing.
  `pub_follow_next_change` says what an approval does now: the number of the newest live message, as `typed` (a person has to change it) or
  as `own` (Simple changes it), a typed one that is online `beside` an own one, and whether the channel has another destination since then.
  Words about one message ask `pub_follow_typed_number_of` with its publication, never the post.
- Only an approval takes a withdrawal back. A message left to a person keeps its alert while a new text is written: when a correction from before
  the withdrawal lands, the alert goes to the new publication with the same reason (`pub_follow_stays_withdrawn`). The same holds
  when the deletion was asked for and then given up, because the channel lost `CAN_DELETE` or a person has to do it. A first send that was
  withdrawn on its way (`withdrawn_for` in `posting_book`) is taken down when it lands, whatever text was written or approved since.
  When Simple cannot take it down but can change it, a text that was approved as a new post meanwhile becomes stale
  (`editorial.post_stale`): its approval did not cover a change of that message, and a new `approve` does.
- `editorial.pub_live` of a post that was withdrawn while its call ran is treated like a withdrawal of a live post: `DELETE`
  when the channel can, else the alert with the withdrawal's own reason. The message id comes from the event, because the book
  does not have it yet. A second report of a live publication asks for nothing. When an edit goes live after the withdrawal
  was left to a person, the alert is given again for the edited publication; when no deletion of the old publication is asked, runs or
  worked, the edited one is deleted.
  The channel can answer the edit while a deletion of the old publication waits, and the deletion is then given up before
  `editorial.pub_live` arrives (the clocks tick apart). The edited message is online all the same, so it counts again: its mark goes and the alert is given.
- A `DELETE` that worked also closes the publication of the edit that had changed the same message, also when the edit's answer was
  lost.
- `editorial.pub_live` by the system, confirmed, for a publication that a person had closed as "not online" (mark `WITHDRAWN`, no `DELETE`
  action) opens it again: the mark goes. When no newer send may be online (`pub_follow_newer_is_out`), an approved or planned new text gets
  `editorial.post_stale`, so nothing goes out beside it. In both cases `editorial.pub_follow_alert` tells a person, reason `CHANGED`
  (`PERSON` for a withdrawn post). `pub_follow_left_online` names such a publication to `posting_facts` and `posting_ask`.
- `channels.gone` with `absent_count` of 3 or more (`CHANNELS_GONE_CERTAIN_CHECKS`) emits `editorial.pub_follow_closed`
  reason `WITHDRAWN` when the publication is live, has no mark, its number was not typed by hand and its channel still
  has the destination of the send. The reason means "no longer on the channel"; no person is named, and the views say
  that the service no longer has the post. A `gone` with a smaller count closes nothing.
  Only a number that the service answered to Simple's own send is closed, also after corrections of that message; a number
  that a person typed or that a look found closes nothing.
- `editorial.pub_live` for an edit action emits `editorial.pub_follow_closed` reason `SUPERSEDED` for the old
  publication; `channels.ended` for a delete result `LIVE` emits `editorial.pub_follow_closed` reason `WITHDRAWN`,
  and `CONTENT_REFUSED` emits `editorial.pub_follow_alert` reason `FAILED` for a deletion, `CHANGE_REFUSED` for an edit. Neither is
  asked again by itself. `AUTH_REFUSED` changes nothing: the edit or
  delete stays queued in `chan_sync` and goes out after a person switches the channel on.
  While the deletion of that old message waits or is out (`pub_follow_deletion_waits`), the change itself is closed instead: the
  message is on its way down, the old publication keeps its deletion, and no second one is asked.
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
| `pub_follow_online_of` | the publication of a post that is online now, NULL for a withdrawn post |
| `pub_follow_left_is_asked` | whether the deletion of a withdrawn post will be asked for by itself |
| `pub_follow_unclear_of` | the publication of a post whose answer was lost, for the send or for a change |

`pub_follow_open_refusal` and `pub_follow_open_loss` name the message when nothing else of the post is online. `withdraw` of
`posting_ask` emits `pub_follow_op` `DELETE` once more for a refused deletion; the fold then counts `asked_again`.

## Limits and failure cases

- Actions and marks are capped at 4,096 each; excess entries increment `dropped`.
- `editorial.pub_live` by a person sets the mark `SEEN` when there is none. `pub_follow_mark_for` does not return it: the message counts as online.
  When the deletion of such a message is answered "not found" (`channels.ended` with result `LIVE` and an HTTP status of 300 or more), that is no
  proof that it is gone: the action becomes `FAILED` with reason `PERSON`, an `editorial.pub_follow_alert` asks a person, and only
  `editorial.pub_follow_closed` (`resolve` with "not_online") frees the way for a new text.
- Stored open/closed marks are sticky: a mark with a non-zero state is never overwritten by a different mark (only a find by the
  system takes a `WITHDRAWN` mark away);
  closed records keep `SUPERSEDED` over `WITHDRAWN`.
- Invalid operations, alerts, closed records, channel ids, revisions, reserved bytes, lengths, zero ids, or tail
  lengths are ignored without changing state.
- Out-of-range remote ids (over 128 B) or missing `CAN_EDIT`/`CAN_DELETE` flags fall back to alerts; unknown
  channel outcomes become `UNKNOWN` and are never retried.
- Loops that look for one post walk the publications through `publications_next_of`, at most `PUBLICATIONS_CAP` (4,096) slots per call;
  `pub_follow_number_owner` and the other whole-book questions scan at most the same cap.

`tests/pub_follow_late_test.c` covers a desk post that went live after it was withdrawn or changed,
`tests/pub_follow_found_test.c` a typed number and an old post that is online after all,
`tests/pub_follow_withdraw_late_test.c` a withdrawn post on every kind of channel,
`tests/pub_follow_withdraw_edited_test.c` the deletion of a message that was edited.
