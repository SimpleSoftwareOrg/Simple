# posting.content

Shared read-only content selector for `systems/posting` (`systems/posting/shared/posting_content`).
It folds editorial facts, routing/channel settings, and mirrored Venue calendar facts so every channel codec reads one
content handoff by `pub_id` without per-codec stub selectors.

| Part | Content |
|---|---|
| module / selector | `posting.content` (`posting_content_module`) |
| folds | 26 editorial entries (posts, missed posts, pictures of composed posts, pubs, follow ops, closed follow ups, channels, routes, route ids, route story, route form, picture prefix, image base, rule zone, editors) and 7 foreign calendar entries |
| formatter | Calls `lib/fmt/post` (`post_pick_images`, `post_format_title`, `post_format_text`) in the helper `systems/posting/editorial/posting_content_shape` |

The seven texts of an event are checked and cut out by `../posting_event_texts`, an edit or deletion fact is checked by
`editorial_pub_follow_op_valid` in `../../editorial/editorial_follow`.

## A channel worked by hand

`posting_content_by_hand` is true while the last `editorial.channel_set` or `editorial.channel_desc` says manual or desk; `desc.mode` always says the same.
`posting_content_lookup_to_call` is `posting_content_lookup` for the codecs: it finds nothing for such a channel, so a call that was already
queued is stopped right before it leaves. Everybody who only wants words uses `posting_content_lookup`.

## What `posting_content_lookup` returns

- `channel`, `mode`, `pub_state`, `post_id`, `revision`, `lang`
- `approved`: `1` only when this post may be sent now, see "The approval". `approved_edit`: `1` when an edit of the live post may go out
- `text`: exact approved text bytes from `editorial.post_drafted` (never mutated)
- `images[0..image_count)`: ordered variant names and resolved public `https://` addresses (empty unless `editorial.image_base_set` is set and the URL matches it at a `/` boundary), as the service gets them, see "Pictures"
- `route_ids`: up to 4 far-side ids (up to 64 B each, with kind) matching an enabled `editorial.route_set` or falling back to channel default (`route_id = 0`);
  the rule is that of the post as it is now, also for a publication of an older revision
- `place_moved`: the route names another place than at the approval. `message_moved`: the message this publication edits or deletes does not
  stand where the route points now, or nobody knows. A codec asks `message_moved` right before an edit or a deletion; it means nothing for a send
  - `posting_route` decides which route fits, for the event as it is now: its brand, extra brands, kind and whether it has a name.
    Only when the event is not held do the brand and kind written in the post decide.
- `account`: 1 when the channel works with its test account, 2 with its live account. The codec takes the key of that account and never the other
- `story`: `1` when a matching enabled route's `editorial.route_story_set` is 1, or its explicit 0/1 override is absent and the channel default (`route_id = 0`) is 1; `0` otherwise
- `remote_id`: stored from `editorial.pub_live` when available
- `event_slug`: the newest `calendar.event_slugged` text (at most 56 bytes), empty until one is folded
- `event_id`, `event_title`, `event_start_utc`, `event_end_utc`, `start_offset_s`, `end_offset_s` (offsets marked absent when `editorial.rule_zone_set` is unset; times marked absent when `calendar.event_set` is absent or removed)
- `sent_start_utc`, `sent_offset_s`: the start of the event the text was written for. A send goes out only while it is the event's start, so it is
  the start that was sent, also when the event has moved since; 0 for a draft or without a zone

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
| `edits_live`, `can_edit`, `live_picture` | the next approval changes a live post; the channel can edit; the live post has a picture |
| `pictures_why` | 0: every picture has an address under the picture base and the channel sends that many (`picture_count`, `picture_max`). It is separate from `send_why`: `approve`, `schedule` and the manual pack refuse by it, and each codec refuses with its own code |
| `lost_why` | why the approval was lost when the post went stale |
| `earlier_why` | the same, kept when a new draft of the post is written |
| `approved`, `current` | the button when it was approved and now |
| `for_edit` | 1: approved while an older revision was live; 2: approved while the event did not hold. Neither opens a send |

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
`channels.started` until `channels.ended` says that nothing went out; one that was withdrawn before never starts, and holds nothing back. Other posts on the channel are not held back.
`posting_content_stays_online` is the narrower question for words, lengths and pictures: is a message online that is to stay? A message on the
way out holds back the new text, but that text is a new post, with its own picture and its own steps.
Where the channel can edit it and the approval was given for a new post, `send_why` is `POSTING_APPROVAL_OLD_CAME`: the older message came
online, or was found, after the approval. `EDIT_ONLY` stays for an approval that was given for a change.

`posting_content_held_why(state, pub_id)` is about a planned post that Simple itself did not send: the `send_why` that today's rules give at the
moment the refusal is folded. It is not a recorded cause. The channel's code refused one or more steps before, perhaps for another cause.
`POSTING_CONTENT_NOT_HELD`: no refusal by Simple, or one that is not recognised as such. `POSTING_CONTENT_HELD_UNKNOWN`: Simple refused, and
today's rules see nothing in the way. A replay of an older log gives what today's rules say about it, not what the rules said then.

A post whose text is empty, or holds nothing anybody can see (`posting_utf8_says_something`), does not go out: the cause is
`POSTING_APPROVAL_NO_TEXT` in `route_why`, when no picture problem holds the post already, and in `send_why` and `edit_why`
where the post would otherwise go, also for an approval given before this rule.
The one exception is `posting_content_goes_bare`: a post of an event on a channel that sends the event as its own fields, whose
route's form has an empty `parts` list, was made without a text on purpose.

`posting_content_waits_only_for(state, pub_id)` answers whether an approved text has no time yet and could be scheduled as soon as the
publication `pub_id` is known to be gone. `resolve` uses it for its last sentence; it decides nothing about sending.

`posting_content_has_no_place(state, post_id, &route_id)` answers that a post of an API channel has nowhere to go and is not online, and
gives the route whose ids are missing: 0 is the channel's default, another number is a route that has ids, but none that names a place.
`posting_content_goes_nowhere(state, post_id)` is true when such a post is approved or planned and nothing else holds it. It reads the same
applied route as the approval check, so the lists, `schedule` and `approve` cannot disagree. Manual and desk channels never ask for a place.
`posting_content_change_has_no_place` answers the same for a post that is online in an older version: a correction needs the old destination.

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

`pc_take_approval` keeps the setup of the channel with the approval. Every fact that can change it (routes, ids, story, the event's brand and
kind) is compared for all approved posts that are not live (`pc_note_changes`), in the order of the log. The picture base, the
prefix and the zone hold for many posts, so their changes are counted and compared when somebody asks. The hash does not cover them.

## Pictures

A calendar post takes its pictures from `calendar.event_images_set`, a composed post from `editorial.post_images_set`. The rules and the
book are in `shared/posting_pictures`. A list that breaks a rule is ignored and counted in `unapplied`.

| Function | Answer |
|---|---|
| `posting_content_pictures_of(state, event_id)` | the stored rows of that event |
| `posting_content_picture_count(state, post_id, &pictures)` | `named`: pictures the post names; `ready`: those with an address that can go out |
| `posting_content_picture_out(state, &picture, &address)` | the address as the service gets it; false: this picture does not go out |
| `posting_content_pictures_check(state, event, tail)` | 0 when the list can be stored and every address is under the image base, else a `posting_pictures_why` |

The fold keeps an address outside the image base, and a lookup returns that picture without an address (`has_url` 0). A changed address changes
the hash, so the approval no longer holds.

`editorial.image_form_set` gives a channel a picture prefix. A calendar picture goes out as `<base>/<prefix><path>`, or with
the path in place of the `*` in `jpeg/*.jpeg`; a composed post's picture and a finished `.jpg` or `.jpeg` go out as stored (rules: `shared/posting_route`). `lookup`, the count and `show` ask one
function. The prefix is not part of the hash: the approved picture is the stored address. A picture that has no address left with
the prefix is not `ready`, so `approve` refuses it and no channel calls. Viber takes only addresses that
end in `.jpg` or `.jpeg`, so a plain prefix does not help there and `jpeg/*.jpeg` does; `editorial/approval_words` refuses such a post before the approval.

An edit of a live post sends its text alone, so its pictures hold up nothing (`pictures_why` 0). `live_picture` is what was sent with
the post, whatever the newest draft names.

## The form of a route

`editorial.route_form_set` is kept in the same table as the routes. `posting_content_post_form_of(state, post_id, &form)` is the form
of a stored post, false when no fitting route has one. An invalid form or prefix changes nothing and counts in `unapplied`.

## The button's address

`posting_content_button_of(base, slug, &button)` is the only place an event page's address is put together.
`base` is the route id of kind 8 (`other`), `slug` is `event_slug`. The address is base, slug, `/` (at most 121 bytes).

| `status` | When |
|---|---|
| `NONE` | no `base`: there is no button |
| `ADDRESS` | `address` holds `len` bytes |
| `BAD_BASE` | not `https://` host, optional numeric port and path ending in `/`; or it holds a user part, `?`, `#` or `\` |
| `NO_SLUG` | the event has no slug |
| `BAD_SLUG` | over 56 bytes, or a byte outside `[a-z0-9-]` |

## Local time

The arithmetic is in `shared/posting_zone`. `pc_zone_setting` (`src/posting_content_zone.c`) copies the stored
`editorial.rule_zone_set` into its setting field by field; no stored entry gives UTC. A zone that is not valid is not stored.

## Roles

`posting_content_role_of` returns the last folded `editorial.posting_editor_set` role for a person (`0` none, `1` reader,
`2` editor; cap 128 people, last value wins, `role = 0` clears). It lets the channel status tool check reader access.

## Capacities and eviction

| Table | Cap | Eviction when full |
|---|---:|---|
| Posts | 2,048 | None gives up its row; the new post has none and `posts_dropped` increments |
| Publications | 4,096 | None gives up its row; the new publication has none and `pubs_dropped` increments |
| Pictures of composed posts | 128 | see `shared/posting_pictures`; never the row of a stored post that is not live, withdrawn or rejected; else ignored, `unapplied` increments |
| Roles | 128 | extra people ignored; `unapplied` increments |
| Events | 64 | `calendar.event_removed` clears what is not newer than it; else see below |

The rows of posts and publications, their marks, and which one a new post gets, are in `shared/posting_book`. The rows of events are in
`shared/posting_event_book`.

`editorial.posts` checks at build time that both tables have the same number of rows, so a post it accepts has one here (8,624
bytes each, 17.7 MB of the state's 21.9 MB). `editorial.pub_follow` checks the same for `editorial.publications` (600 bytes each,
2.5 MB). A row begins only with the first revision of a post. A later text of a post without a row gets none: nobody knows then
whether an older one is online, so the post can be neither approved nor sent.

A full event table makes room for an unknown event in this order.
1. The ended event with the earliest `end_utc`, ties by lowest event id. An event without its core facts counts as the
   oldest. "Now" is the last tick's time or a newer record time seen since, in whole seconds; an event ending at that time has not ended.
   `clock.tick` is folded only for "now", so that old records that arrive late are judged by today.
   Events that no stored post refers to go first; when there is none, an ended event with posts goes by the same order.
   An arriving ended event never replaces one that ends later, and details of an ended event take no slot.
2. Only for a `calendar.event_set` of an event that has not ended and that is not late: the event with the oldest arrival
   that no post refers to.
3. Otherwise the arriving event is dropped and `events_dropped` increments.

The calendar facts may arrive in any order: `posting_event_times` keeps the highest source number of each kind and of the
removal, and a fact with a lower number changes nothing, whatever its time (`posting_content_history_test`,
`posting_content_order_test`). It adds 69,680 bytes to the state.
`posting_content_dates_test` folds 600 events in log order and in random orders: all 25 upcoming ones are held.

A later lookup of a post whose event was evicted still shows its text, state, remote id and image names. `has_event` and
`has_event_time` are 0, the title is empty and the images have no address. An approval that covered an image address no
longer matches, and an unknown event does not hold, so `approved` is 0 and channels refuse to send that post.

`editorial.route_story_set` (8 B: `route_id` 0..64, `channel` 1..16, `story` 0..1, zero `reserved[4]`) sets a route
override (`route_id` 1..64) or channel default (`0`). `posting_content_route_story_of` returns 1 for a story setting
with route precedence over channel default, 0 for explicit false or unset/out-of-range, and invalid events bump
`unapplied`.

`editorial.channel_account` (8 B: `channel` 1..16, `account` 1 test or 2 live, zero `reserved[6]`) says which account of the service the
channel works with. A channel without it works with its live account, as every channel did before the entry existed. The test account is
part of the place of `posting_route`. So a post approved for one account does not go to the other (`place_moved`, a new approval is
needed), and a message of one account is neither edited nor deleted with the other's key (`message_moved`).

## Limits and failure cases

- Invalid stored fields, reserved bytes, tail length sums, non-`https://` image bases, or non-printable route ids are ignored and increment `unapplied`.
- No allocation, no writable static data, no I/O, no secrets stored.
