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

`posting_content_by_hand` is true while `editorial.channel_set` or `editorial.channel_desc` says manual or desk (`shared/posting_channel_mode`). `mode` and
`desc.mode` both hold the mode that counts, not what the descriptor alone said, so a reader may ask either; `mode_said` holds what both sides said.
`posting_content_lookup_to_call` is `posting_content_lookup` for the codecs: it finds nothing for such a channel, so a call that was already
queued is stopped right before it leaves. Everybody who only wants words uses `posting_content_lookup`.

## The last look before a call leaves

`posting_content_stays` says why a new post must not leave now although it was handed over: it is later than the missed limit, its channel is
switched off or disabled, or its day became quiet after that. It folds `channels.switch_set`, `enabled` of `editorial.channel_set` and
`editorial.channel_desc` (the later of the two counts), `editorial.missed_limit_set`, the quiet dates and the quiet weekdays into a
`shared/posting_last_look` book. Only `SEND` and `PUBLISH_STEP` are judged; a look, a correction and a deletion go.
`posting_content_lookup_to_call` finds nothing for a post that stays, so the codec refuses the call as not sent. `channels/chan_sync` asks the
same function and puts the post back or tells a person.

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

`../posting_send_check` is the one check of what may go out and says why not; the functions
here that take a state ask it. The folds keep what it needs.

**What of this post is online?** `posting_content_out_of_any(state, post_id)` counts every message of the post, also that of its present text. `posting_content_out_of_post(state, post_id)` and `posting_content_out_of_pub(state, pub_id)` answer it from the
rows of all its messages (`posting_book_out_of`), and `older_live` is worked out from the same rows. The sender asks the second one right
before every call that makes a post: any answer but `NONE`, or no free row, and nothing goes out.

**The hash of now** is kept in the row of every approved post, for the check on every tick. The folds that change something it covers
compute it again: the post and its pictures; the event with name, address and pictures, also when its row goes to another event; the
route and its ids; the channel's descriptor; the approval itself, whose end clears it. `posting_content_glance` reads the kept hash;
`approve`, `schedule`, a planned time and the sender always compute it fresh. `posting_content_kept_test` compares both after every record.

`posting_content_held_why(state, pub_id)` is about a planned post that Simple itself did not send: the `send_why` that today's rules give at the
moment the refusal is folded. It is not a recorded cause. The channel's code refused one or more steps before, perhaps for another cause.
`POSTING_CONTENT_NOT_HELD`: no refusal by Simple, or one that is not recognised as such. `POSTING_CONTENT_HELD_UNKNOWN`: Simple refused, and
today's rules see nothing in the way. A replay of an older log gives what today's rules say about it, not what the rules said then.

Whether a post has a destination at all is answered by the helper `editorial/posting_out`.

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

`posting_content_week_test` plays random calendars of 20, 60, 68 and 90 events, in order and with a quarter of the facts
delayed by at most 6 places, against a model that keeps only the highest source number for each event's core, name and
removal; it approves one post without an event at random facts and checks every change of a remembered public, not ended
event of the seven days, the reverse holds with no remembered change, and the one accepted late removal of a name the book
lost with its seat. Every loop is bounded by the fixed caps: 16 seeds per case from 251 to 266, 90 events, 4 action rounds,
450 facts per calendar, and 6 late places; the delivery schedule is a counting sort linear in the facts, the model remembers
at most 90 events per approval, each fact checks one event, and each product fold scans at most the fixed 512 time rows or
64 book seats once, so no search restarts at every sign or row.

`posting_content_names_test` tells `editorial.post_names_set` with 1 to 8 events of each random calendar before the
approval, remembers at the approval the public, not-over events in the week or named, and checks every change of a
remembered event and every miss against the same model as `posting_content_week_test`: 200 calendars of 30 events in
25-seed cases and 60 of 90 events in 10-seed cases, each case under the two-second san bound. At least a quarter of
the holds caused by named nights come from a night outside the week; an empty list equals no list; a list after
the approval is not agreed, but its nights hold the post. The row of the names follows the post: a draft, waiting from the approval on, online or stopped
when withdrawn, rejected or online, a draft again with a new text. As in the product no approval is given while an event has no seat. Every loop is bounded by the fixed caps: 90 events, 4 action rounds, 450
facts, 6 late places, 8 names picked by scanning at most 90 events per name, 25 or 10 seeds per case, and each fold
scans at most the fixed 512 time rows or 64 book seats once.
