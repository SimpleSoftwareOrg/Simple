# posting_send_check

Says whether a post may go out now, as a new message or as a change of the one online, and names what is in the way. It also writes into a
post's row what an approval keeps, and what ends with it. Plain values, no state and no events: `../posting_content` holds the rows, reads the
facts and calls these functions.

| File | What it does |
|---|---|
| `posting_send_check.c` | the judgement: `posting_send_judge`, and `posting_send_glance` with the hash that the row keeps |
| `posting_send_hash.c` | the hash of what the post holds now, fresh or kept in its row |
| `posting_send_approval.c` | an approval is taken or dropped |
| `posting_send_place.c` | where the post goes now, whether that changed, and whether a message stands there |
| `posting_send_pictures.c` | the pictures of a post and the addresses that the service gets |
| `posting_send_sent.c` | what a send was made with: place, title, start |

`posting_send_facts` points to the caller's rows and holds what is known of one channel (`posting_send_channel`): make it for the channel of the
post you ask about. A channel that is not known has zeros, so it can neither edit nor send an event, and has no limit for pictures.
`posting_content_approval_of` and the other functions that take a `posting_content_state` are in `../posting_content` and ask here.
The tests are in `../posting_content/tests`: every case goes through the folds that fill the rows.

## The approval

`posting_content_approval_of(state, post_id, &found)` is the one check. `show`, `approve`, `schedule`, the sweep in `drafting` and the
channel codecs right before a call (`posting_content_lookup`) all use it. It computes the hash of `shared/posting_approval`
(version 3) from the facts held now, compares it with the approved one and looks at the event.

| Field | Meaning |
|---|---|
| `send_why` | 0: the post may be sent. `edit_why` is 0, the event is published and starts when the post was written for, the button has an address or there is none, the approval was given for a send, a rule sends an event's post here, and no setting changed |
| `edit_why` | 0: the hash is the approved one, and the event's title, start and end are those of the approval. The event need not be published |
| `event_why` | 0: the event holds, or the post has the no-event mark. Else removed, in the calendar without room here, or unknown |
| `route_why` | 0, or: no rule sends this event here, or the channel has places only for other brands (asked at `approve` alone) |
| `marks` | the settings that changed after the approval (`posting_route_marks`); `place_changed_us` is when the place first changed |
| `route`, `subject` | what holds now: place, story or feed post; and for which brand, kind and language |
| `approve_again` | 1: the post went stale by a changed setting or an older message that came online; a new approval is enough |
| `edits_live`, `can_edit`, `live_picture` | the next approval changes a live post; the channel can edit, and no person posted the message that is online by hand; the live post has a picture |
| `pictures_why` | 0: every picture has an address under the picture base and the channel sends that many (`picture_count`, `picture_max`). It is separate from `send_why`: `approve`, `schedule` and the manual pack refuse by it, and each codec refuses with its own code |
| `lost_why` | why the approval was lost when the post went stale |
| `earlier_why` | the same, kept when a new draft of the post is written |
| `approved`, `current` | the button when it was approved and now |
| `for_edit` | 1: approved while an older revision was live; 2: approved while the event did not hold. Neither opens a send |

The address of the button stands beside the place in the ids of the channel, so it goes away with the place. For a new post `send_why` is then
`POSTING_APPROVAL_SETUP_CHANGED`: the place is the cause, and a new approval is enough. Another address, or an address that goes away while the
place stays, is `POSTING_APPROVAL_BUTTON_CHANGED`.

`send_why` is `POSTING_APPROVAL_UNCLEAR` while the answer to a send of another revision of the post is lost
(`posting_content_unclear_pub`): a send now could be a second message. A lost edit does not count, it makes no message.
The channel has the answer a moment before the publication tells it (`channels.ended`, live or unknown). In that moment
`posting_content_lookup` already gives `approved` 0 for another revision. A send that only waits for its next try does not count.
A desk run counts from the moment a worker holds it, because nobody can tell whether the worker has pressed send already.

`without_number` is the publication that is online without a known number, on a channel that can edit
(`posting_content_without_number`). An approval would then replace nothing, or make a second message, so the cause is
`POSTING_APPROVAL_NO_NUMBER` until `resolve` gets the number or hears that the message is gone. In the second case
`editorial.pub_follow_closed` marks the publication as closed, the post counts as not online, and the next approval is for a new post.
A change that is closed as `SUPERSEDED` went into a message that a newer one replaces, or that is being deleted. In the second case the
message stays on the way out: the change does not make it a live post again.
A confirmed `editorial.pub_live` by the system opens it again: the old message is online, so nothing new may go out beside it.

**May an older message of this post still be online?** `older_live` is the one answer, and every way out asks it: `approve`, `schedule`, the
week, the rhythm, and once more right before the call. Unless the new text replaces that message, `send_why` is then
`POSTING_APPROVAL_OLD_ONLINE`: a send now would be a second message, whoever asks for it. It ends when the message is known to be gone:
`editorial.pub_follow_closed` `WITHDRAWN`, after a confirmed deletion, a certain look, or the word of a person (`resolve` `not_online`).
Asking for the deletion is no proof, and neither is `withdraw`. A post that was withdrawn while its send was on its way counts the same
(`posting_book_withdrawn_send`): its message may come online any moment, and it is deleted then. A send is on its way from
`channels.started` (`SEND` or `PUBLISH_STEP`) until `channels.ended` says that nothing went out; one that was withdrawn before never starts, and holds nothing back. Other posts on the channel are not held back.
`posting_content_stays_online` is the narrower question for words, lengths and pictures: is a message online that is to stay? A message on the
way out holds back the new text, but that text is a new post, with its own picture and its own steps.
Where the channel can edit it and the approval was given for a new post, `send_why` is `POSTING_APPROVAL_OLD_CAME`: the older message came
online, or was found, after the approval. `EDIT_ONLY` stays for an approval that was given for a change.

A post whose text is empty, or holds nothing anybody can see (`posting_utf8_says_something`), does not go out: the cause is
`POSTING_APPROVAL_NO_TEXT` in `route_why`, when no picture problem holds the post already, and in `send_why` and `edit_why`
where the post would otherwise go, also for an approval given before this rule.
The one exception is `posting_content_goes_bare`: a post of an event on a channel that sends the event as its own fields, whose
route's form has an empty `parts` list, was made without a text on purpose.

`posting_content_waits_only_for(state, pub_id)` answers whether an approved text has no time yet and could be scheduled as soon as the
publication `pub_id` is known to be gone. `resolve` uses it for its last sentence; it decides nothing about sending.

`posting_content_sent_place(state, pub_id)` gives the place a publication was sent to, or `NULL` when it is not known.
`posting_content_place_held(state, pub_id)` answers whether the route of its post still names that place. It compares the ids, so a
place that was changed and changed back holds again, whatever was approved in between. Not known counts as not held. Without this a number that a person gives for an old message would be read as a message of the new chat.
`posting_content_is_beside_live(state, post_id)` answers whether an older revision of the post is online. Its new text either changes
that message or, without the edit right, is not sent while it is there. The weekly batch asks it, so such a text neither waits for the
week nor holds it up, and no time is proposed for it.

`sent_again` is set when a publication whose answer was lost is made due again, and when a
person says that a post counted as online is gone. A new revision keeps it. From then on `send_why` is
`POSTING_APPROVAL_EVENT_BEGUN` as soon as the event has begun: the call may wait for its channel longer than that.

A post without an event has no start that ends it: `phase` is always `POSTING_PHASE_AHEAD`, and neither `sent_again` nor `starts_past`
looks at the time it was written for. How late its call may leave is bounded by the missed limit alone.

An approval in an older form holds for nothing: it asks for a new one. An approval given while an older revision is live, on a
channel that can edit, is for the edit. When a person withdraws the post, or the deletion of the publication is asked while no newer one is
live, `older_live` becomes `POSTING_CONTENT_LIVE_LEAVING`: an approval is then no edit, because that message is to go. On a channel that
cannot delete it becomes `POSTING_CONTENT_LIVE_KEPT`: the post is still online, so approvals stay edits where the channel can edit.
