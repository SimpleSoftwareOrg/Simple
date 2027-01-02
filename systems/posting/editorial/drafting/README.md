# editorial.drafting

Pure event-driven module that creates and refreshes post requests from mirrored Venue calendar events.
It holds no writable static data, performs no I/O, reads no clock, and calls no other system module.
It reads Venue calendar facts through `systems/posting/foreign` (`posting.foreign`) and emits only request and
attention events; `posts` decides every post transition. The state and its selectors are in the helper
[`../drafting_book`](../drafting_book/README.md); `drafting.h` includes them.

Design sources: [docs/posting/content.md](../../../../docs/posting/content.md),
[docs/posting/records.md](../../../../docs/posting/records.md), and
[docs/posting/channels.md](../../../../docs/posting/channels.md).

Text, pictures, used fields and source hash come from the helper `systems/posting/editorial/draft_form` with one call,
`drafting_build`. It looks up the form of the event's route, the time zone and the channel in `posting.content`. A route
without a form keeps the draft of `systems/posting/editorial/draft_text`, byte for byte.

## Inputs folded

Foreign Venue calendar facts (`posting.foreign`):
- `calendar.event_set` (61440): created, changed, published, cancelled, or hidden
- `calendar.event_named` (61441): event display name (up to 56 B)
- `calendar.event_slugged` (61442): event slug (up to 56 B)
- `calendar.event_removed` (61443): event removed
- `calendar.event_content_set` (61444): DJs, EN/BG descriptions and teasers, EN/BG dress code, and cut bits
- `calendar.event_tickets_set` (61445): ticket rows and ticket cut bit
- `calendar.event_images_set` (61446): ordered image variants, public HTTPS URLs, and image cut bit

Editorial catalog entries (`posting.editorial`):
- `editorial.route_set`, `editorial.channel_set`, `editorial.planning_window_set`
- `editorial.channel_desc` (heard, not kept: the limits of a channel are part of a draft made with a form)
- `editorial.route_form_set`, `editorial.rule_zone_set`, `editorial.route_ids_set`, `editorial.route_story_set`,
  `editorial.image_base_set`, `editorial.image_form_set`, `editorial.channel_account` (heard, not kept: `posting.content` keeps them)
- `editorial.post_drafted`, `editorial.post_stale`, `editorial.post_approved`, `editorial.post_scheduled`,
  `editorial.post_rejected`, `editorial.post_withdrawn`
- `editorial.pub_due`, `editorial.pub_live`, `editorial.pub_attention_needed`
- `clock.tick`, `clock.wake`

Shared selector (`posting.content`):
- `posting_content_route_story_of` supplies each route's story setting, fed by `editorial.route_story_set` folds in
  the shared content module.

A message stops being online for drafting at `editorial.pub_follow_closed` (Simple deleted it, a person said it is gone, or a new
version took its place). The fold forgets it, so a later change of the event raises no attention for it. A look that does not find a
message (`channels.gone`) does not close it.

## Outputs emitted

- `editorial.draft_wanted` (revision 1, system actor, at most 16 per step or tick)
- `editorial.edit_wanted` (revision + 1, system actor, at most 16 per step or tick)
- `editorial.stale_wanted` (reasons `EVENT_CHANGED` 1, `RULE_CHANGED` 4, `CHANNEL_DISABLED` 5, at most 64 per step; in a tick
  1 to 4, at most 4)
- `editorial.withdraw_wanted` (reason `EVENT_REMOVED` 2 or `EVENT_CANCELLED` 3, at most 64 per step)
- `editorial.pub_attention_needed` (reason `EVENT_CHANGED` 1, `REMOVED` 2, `CANCELLED` 3, `HIDDEN` 4, `ADDRESS_CHANGED` 5,
  at most 64 per step)
- `clock.wake` (immediate follow-up, next planning-window opening, or within an hour while a route is switched on)

## One place writes drafts for a setting

A setting (route, channel, channel description, planning window, form, time zone, feed post or story) records only itself. In its
own step this module writes no draft: it marks what the tick leaves alone (a text of a person, an approved, planned or story post) and
asks for a tick after 1 second. The tick writes all drafts that a setting asks for, 16 new and 16 written anew each time, until
nothing is left. A restart between a setting and its drafts is the same case as any other. A calendar fact is different: it names
one event, and its drafts are still written in its own step.

- `drafting_look_ahead` counts what the next ticks write: `fresh` new drafts and `anew` drafts whose hash is no longer the hash of
  today. A setting that was just heard goes in with the call, so the answer of a setting names a counted number. It counts a place
  once when two rules reach it, and it leaves out what the tick leaves out.
- `drafting_is_behind` says whether the next tick replaces one draft. `approve` and `approve_period` ask it, so nobody approves a text
  that is about to go. A stale post whose new text cannot be written is not behind: a person decides about it.
- `drafting_put_undrafted` writes the `answer_words_no_draft` lines for each route matching one event that has no draft yet
  and cannot be built (`src/drafting_undrafted.c`).
- `drafting_count_soon` returns `fresh + anew` from `drafting_look_ahead` for one `(state, content, now_utc)`.

## Identity, content, and change rules

- `post_id` is the first 16 bytes of `SHA-256(event_id || channel || lang)`.
- `source_hash` is a two-level SHA-256 over core event fields, name, slug, DJs, language-specific teaser, description,
  and dress code, ticket rows, ordered image rows (including public URLs), language cut mask, and language.
- Draft text assembles name, short description, full description, `Lineup:`, `Dress code:`, `Tickets:` (EUR cents,
  `free` at 0, `(per couple)` when set), and a reserved `Cut: ...` suffix naming set cut bits for that language.
- Text is capped at 8,192 bytes on a valid UTF-8 boundary while keeping the `Cut: ...` suffix intact.
- Images hold up to 4 ordered variant names (`a-z`, `0-9`, `-`, 32 B zero-padded slots), never URLs or bytes.
- Published events inside `[event_start_utc - days_before * 86400, event_start_utc)` get one draft per enabled route
  on an enabled channel matching `brand` (or `extra_brands` when flagged), `kind_mask`, and `require_named`.
- Changed published events refresh `draft`, `stale`, and `rejected` posts no person edited (`edit_wanted`), mark `approved` and
  `scheduled` posts stale (`stale_wanted`), and emit `editorial.pub_attention_needed` for live publications
  (`EVENT_CHANGED`) while counting them in `drafting_live_changed_count`.
  A withdrawn post is left out, also while its deletion has no answer: the person has already said what shall happen to it.
- On a story route (`posting_content_route_story_of` from `posting.content`), a changed post never gets
  `edit_wanted`: it emits `editorial.pub_attention_needed` with reason `EVENT_CHANGED` for the derived
  publication id, or notifies live publications of that post, and marks approved/scheduled non-live posts stale.
- A form that is set, changed or removed, and a changed time zone, write the drafts of all upcoming events they touch again:
  16 in every tick, the nearest first, one second apart, and none in the step of the setting. No list of the remaining work is kept: a tick compares
  each draft's `source_hash` with the hash of today, so the work goes on after a restart, and a second change in the middle
  starts over with the newest form. Drafts older than a form that is already in the log are renewed the same way after an update. Approved and scheduled posts go stale and ask again. A live post stays as it is and raises no
  alert. A story draft goes stale in the step of the setting (at most 64), a draft that can no longer be built in the tick (at most 4).
- A text that a person edited is never replaced, not by a form, a time zone or a change in the calendar. A draft goes stale with
  `EVENT_CHANGED` after a change in the calendar and with `RULE_CHANGED` after a form or time zone; `show` prints the new text beside
  it. An edit keeps the hash of the text before it, so for these posts the hash before the change is compared with the hash
  after it: a repeated fact asks nobody again.
- An approved correction of a live post goes stale when the event changes again before it went out. If the text is Simple's own, the next
  tick writes it anew, so a person only looks and approves: the live post stays as it is until then. A text of a person stays.
- Otherwise a tick never touches a post that a person edited or approved (`touched`). A new revision by Simple clears the mark. When one change
  meets more than 64 posts that must go stale, the rest follows in the next ticks, 4 a second: approved and scheduled posts by the
  approval check, drafts by a mark (`marked`, set by the fold of a zone rule or of a route or channel that goes off, only when more
  than 64 posts are concerned). The tick asks for a marked post only while its reason still holds; a new revision clears the mark.
  A form belongs to one channel and language, so it never meets more than 64 posts.
- An event can change while a post or its correction is on its way to the channel. The post goes stale and its publication is
  marked, so a new draft written before the answer does not hide it; when the
  call then ends with `editorial.pub_live`, the old facts are online, so the tick a second later emits
  `editorial.pub_attention_needed` (`EVENT_CHANGED`) for that publication, once. Nothing is sent and no text is replaced.
  A desk channel is left out: `pub_follow` tells of it with an alert of its own.
  A post that is stale already, or whose newest text was rejected, is asked nothing, so the fold of the changed fact marks its
  publications that are still out. A change of the pictures alone marks nothing.
- `changed` says which facts of the event changed since a person wrote the text (`draft_event_changed_bit`).
- With a form and no time zone rule nothing is drafted; the event waits. So does an event whose name and date do not fit the
  form's text limit. `where` says which of the two it is, and the first tick after the cause is gone makes the draft.
- A change of the pictures alone says nothing about a live post: no channel gets a new picture for a live message, so there is no
  `editorial.pub_attention_needed` and no new draft. For a live post every calendar fact is judged by what this fact changes, so the
  old picture is not told later by a fact that does not concern the post.
- A cancelled or removed event withdraws its posts, live ones too, also after a rejected correction; `pub_follow` then takes the
  message down. A hidden event withdraws only a post that has nothing online and no send under way. A live post stays online with one
  `editorial.pub_attention_needed`, also when a correction waits, is approved or is under way: a waiting correction stays a draft,
  an approved one goes stale. If the answer of a first send comes after the hiding, the attention follows on the next tick. A
  correction that lands while the event is hidden is told on the next tick too: its landing closes the alert of the message it
  replaced. Hiding and showing again ask anew each time (`asks_anew`), whatever this publication was told before.
  A withdrawal closes that alert, for a person has decided. When a new text takes the withdrawal back while the event is still
  hidden and the message is online, the next tick tells it again.
- After a change of an event's core, slug or pictures, of the route ids, or after an update of the program, the next tick checks
  every approved and planned post with `editorial/approval_watch`, also posts without a route. A post whose approval no
  longer holds goes stale once; a live one gets one attention and stays as it is. At most 4 in one tick, then a wake of 1 s.
- A setting that can take an approval away (destination ids, feed post or story, picture folder, picture prefix, time zone) asks for a
  wake of 1 s while a post is approved, so that the post turns stale at once (`drafting_setup_test`).
- Disabling a route or channel stops new drafts and marks unmatched unapproved drafts stale (`CHANNEL_DISABLED`).

## Selectors

| Function | Purpose |
|---|---|
| `drafting_window_days` | Planning window in days (default 30, bounds 1..365). |
| `drafting_routes` | Copies configured routes sorted by `route_id`. |
| `drafting_channels` | Copies configured channels sorted by channel number. |
| `drafting_event_channels` | Sorted unique channel numbers that have posts for an event. |
| `drafting_look_ahead` | How many drafts the next ticks write new and write anew. |
| `drafting_is_behind` | Whether the next tick replaces this draft. |
| `drafting_waiting_count` | Published events with an undrafted route waiting to enter the window (`drafts_later` in `waiting_all`). |
| `drafting_live_changed_count` | Live posts whose published event changed since drafting. |
| `drafting_attention_count` | Publications marked with any attention bit. |
| `drafting_event_cut_mask` | Combined 9-bit cut mask for an event. |
| `drafting_cut_mask_for_lang` | Cut bits affecting a given draft language. |
| `drafting_used_fields` | Cut-mask bits for fields actually used by a draft of `(event, lang, image_count)`. |
| `drafting_unapplied_count` | Count of invalid or over-capacity folded records. |

## Limits and failure cases

- Capacities: 128 events, 2,048 posts, 4,096 publications, 64 routes, 16 channels.
- A full event table frees one ended event for an unknown arriving event: the earliest `end_utc` first, ties by lowest
  event id. An event without its core facts counts as the oldest. An event ending now has not ended.
- "Now" is the last tick's time or a newer record time seen since, in whole seconds (`posting_event_times`).
- An arriving ended event never takes the slot of an event that ends later. Details of an ended event take no slot.
- A late event never takes the slot of an event without core facts, unless it is upcoming and no other slot is left.
- An ended event with no `draft`, `approved` or `scheduled` post goes first. When every ended event has such a post, the
  earliest ended one goes all the same: no post, published or not, holds an ended event's slot. Posts stay stored.
- An event that has not ended is never freed. With 128 of them the arriving event is dropped; it bumps `unapplied` unless
  the fact is late.
- A refused record frees nothing.
- A published `calendar.event_set` of an ended event that holds no slot wants nothing: no draft, edit, stale or attention.
- A freed event's draft goes stale on a disabled route or channel only when no other route covers the post's own channel,
  language, brand and kind.
- Planning window: default 30 days, valid range 1..365 days; out-of-range values are ignored and bump `unapplied`.
- Tick batch cap: 16 `draft_wanted` per tick; excess drafts emit `clock.wake` (`after_s = 1`) for the next tick.
- An event that is set or named outside the window, a channel or window that is set while events are held, and a route that
  is switched on, ask for a tick after 1 second. While a route is switched on every tick asks for the next one within 3,600
  seconds, so a wrong clock cannot end the chain of ticks. With no route on, no such chain runs. Every tick clears `wake_s`.
- State size: `drafting_state` is 3,472,088 bytes; `drafting_scratch` is 36,848 bytes.
- Stored values with bad lengths, counts, ranges, padding, or unknown ids are ignored and bump `unapplied`.
- A refused calendar record for an event not yet held leaves no event slot behind.
- A `post_drafted` whose revision is not newer than the held post's is ignored and bumps `unapplied`.
- `drafting_in_window` and `drafting_waiting_window` guard `start_utc - now_utc` against signed 64-bit overflow.
- Borders check allows `systems/posting/editorial/drafting` to depend on `systems/posting/foreign` and
  `systems/venue/calendar/catalog` (catalogs only; never `systems/venue/shared/venue_calendar_content`).

## Route history

The calendar facts arrive in any order. Each carries its source number, the number of its first record (`ev_source_seq`),
and `posting_event_times` keeps the one with the highest number. A record's time never decides which fact holds.
- A fact with a lower number than the held one of its kind, or than the event's removal, changes no event and emits nothing.
- A late fact (its time is before "now") never makes a draft by itself. It asks for a tick after 1 second (one, however many
  facts), which sets "now" right and drafts from the final state. So does a published event that looks ended and is not held.
- A post keeps `made_seq`, the highest calendar number drafting had taken when the post was made. It hears a cancellation,
  a hiding, a removal or a change with a higher number. It also hears a lower one when posting knew the event when the post
  was made (`event_known`). Else the post stays: its maker saw the event after that fact. This holds for posts of people too.
- A post made before any calendar fact (`made_seq` 0) hears every fact: it is rather withdrawn than wrongly published.

## Tests

- `drafting_model_test` folds random facts with random numbers and wrong times and compares with a highest-number model.
- `drafting_history_test` pins that older facts of all seven kinds and a whole history without a route emit nothing, that
  a history with a route drafts once and on the tick, and that one or two far future times stop nothing.
- `drafting_hears_test` pins the cancellation, hiding and removal of a person's post: numbers below, equal to and above `made_seq`, and a
  post made before any calendar fact.
- `drafting_order_test` pins an approved post whose event moves, is cancelled or is removed: older after newer, one time 50
  years ahead, the clock set back a year, imported facts without a time, and equal times. The highest number decides.

- `drafting_route_test`, `drafting_content_test`, `drafting_change_test`, `drafting_window_test` and
  `drafting_stored_test` cover routing, text, change rules, windows and stored records.
- `drafting_audit_stored_records_test` pins calendar core, name, slug and content refusals and limits.
- `drafting_audit_stored_media_test` pins ticket and image refusals and limits.
- `drafting_audit_stored_config_test` pins route, channel and planning-window refusals and capacities.
- `drafting_audit_stored_posts_test` pins post draft and transition refusals, capacities and accepted edges.
- `drafting_audit_stored_pubs_test` pins publication refusals, capacities and accepted edges.
- `drafting_audit_stored_fold_test` pins unknown kind, wrong length, unknown id and null argument handling.
- `drafting_audit_handlers_calendar_test` and `drafting_audit_handlers_config_test` pin handler refusals and silence.
- `drafting_audit_change_test` and `drafting_audit_withdraw_test` pin change, removal, cancellation, hiding and
  idempotent repeats with and without live publications and disabled channels.
- `drafting_ahead_test` pins the count for two rules to one place, for a withdrawn post and for a draft that cannot be written. The
  gap between a setting and its drafts is in `posting_gap_system_test` and, with the real tools, in `club_life_tick_test`.
- `drafting_undrafted_test` pins `drafting_put_undrafted` (no event, no route, one route without a draft) and
  `drafting_count_soon` (none, one fresh event in window).
- `drafting_form_test` pins a changed form and time zone for drafts, approved, edited, live, story and past posts, and for 17, 23
  and 40 drafts, over restarts and with a second change in the middle.
- `drafting_audit_caps_test` pins sizes, batch caps, window boundary and saturation.
- `drafting_evict_test` pins which event a full table frees; `drafting_evict_history_test` pins 200 past events followed
  by 10 upcoming ones, and equal states after a second fold of the same records.
- `drafting_year_test` runs 312 events over 12 months, each with its draft, and checks equal states after a replay.
- `drafting_audit_selectors_test` pins selector arguments, null defaults, image selection and UTF-8 text cuts.
- `drafting_fuzz` drives stored folds, handler steps and capacity sequences over all input shapes.
