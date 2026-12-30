# posting.system

The system declaration of `posting`, system 7 of Simple.
It declares subsystems `editorial` (slot 1), `channels` (slot 2), and `assist` (slot 4), plus the shared
content selector `posting.content`. The club application links `posting_system`.

| Part | Content |
|---|---|
| shared (1) | `posting.content` (`posting_content_module`, folding editorial facts/settings and mirrored calendar facts) |
| subsystem `editorial` (slot 1) | 17 instances (catalog `posting.editorial`, 70 entries; libraries `clock`, `call`, `declare`, `io`) |
| subsystem `channels` (slot 2) | `chan_sync`, `chan_watch`, `outcall.queue`, `telegram`, `viber_request`, `viber_parse`, `facebook`, `instagram_request`, `instagram_parse`, `gbp`, `chan_setup`, `declare.rows`, `call.unwrap_7`, `chan_keys` (14 instances; catalog `posting.channels`, 35 entries, libraries `clock`, `outcall`, `io`, `call`, `declare`) |
| subsystem `assist` (slot 4) | `desk_jobs`, `manual`, `desk_ask`, `declare.rows`, `call.unwrap_7`, `desk_setup` (6 instances; catalog `posting.assist`, 21 entries, libraries `clock`, `call`, `declare`) |
| foreign catalog | `posting.foreign` (7 Venue `calendar` facts, `call.request_7`, `endpoints.verdict`, 4 Venue `people` facts: 13 total) |
| inputs (58) | 38 `editorial.*` (including `post_images_set`, `route_story_set`, `route_ids_set`, `image_base_set`, `posting_approver_set`, `posting_editor_set`, `rule_week_batch_set`, `io.blob_stored`), 9 `channels.*` (including `key_changed` and `key_page`, pushed by a driver), 11 `assist.*` |
| outlets (9) | `editorial.clock.wake`, `channels.clock.wake`, `channels.outcall.request`, `channels.outcall.request_headers`, `assist.clock.wake`, `editorial.io_blob_part`, `editorial.io_blob_close`, `assist.io_blob_part`, `assist.io_blob_close` |
| budgets | `step_bytes` 4,194,304, `inbox_bytes` 65,536, `inbox_inputs` 8 |

Editorial instances: `posts`, `publications`, `pub_marks`, `schedule`, `editorial_rules`, `drafting`, `posting_ask`,
`posting_alerts`, `posting_view`, `posting_watch`, `declare.rows`, `call.unwrap_7`, `posting_setup`, `week_batch`, `form_setup`,
`posting_compose`, `pub_follow`.

## Wiring

Cross-subsystem reactions follow the `evwire` wake-exception pattern: each receiver folds the foreign
subsystem's event into a bounded queue and posts its own subsystem's `clock.wake`, then drains on its own
`clock.tick`.

- `editorial.pub_marks` folds `channels.gone` directly and serves `editorial.pub_marks` (publication gone marks).
- `editorial.pub_follow` folds `editorial.pub_follow_op`, `editorial.pub_follow_alert`, `editorial.pub_follow_closed`,
  `editorial.pub_live`, `editorial.pub_failed`, `editorial.pub_unknown`, `channels.started`, and `channels.ended`; it
  reads publications, posts, drafting, posting content, and its own selector, and emits follow operations, alerts,
  closed marks, revisions, addresses, and channel commands for live edits and deletes.
- `editorial.posting_alerts` binds slots 0..12 to `channels.switch_set`, `channels.alert`, `channels.ended`,
  `channels.confirmed`, `assist.manual_opened`, `assist.manual_alerted`, `assist.manual_link_recorded`,
  `assist.manual_closed`, `assist.job_opened`, `assist.job_reported`, `assist.lease_expired`,
  `assist.desk_site_set`, and `channels.story_refused` (fold only), and folds its own editorial alert-raising
  entries including `editorial.desk_cleared`.
- `editorial.publications` binds slots 0..10 to `channels.started`, `channels.ended`, `channels.alert`,
  `channels.refusal_text` (fold only), `assist.job_opened` (fold only), `assist.job_claimed`,
  `assist.lease_expired`, `assist.job_reported`, `assist.manual_opened`, `assist.manual_link_recorded`, and
  `assist.manual_closed`.
- `channels.sync` binds slots 0..3 to `editorial.pub_due`, `editorial.channel_desc`, `editorial.channel_set`, and
  `editorial.pub_follow_op`, emitting `channels.started`, `channels.ended`, `channels.alert`,
  `channels.story_refused`, and `outcall.want` to `posting`'s `outcall.queue` (initialized with `.blobs.system = 7`).
- `channels.watch` binds slots 0..5 to `editorial.pub_live`, `editorial.pub_failed`, `editorial.post_withdrawn`,
  `editorial.pub_due`, `editorial.channel_desc`, and `editorial.channel_set`.
- All five codecs (`telegram`, `viber`, `facebook`, `instagram`, `gbp`) read `posting.content`, return shared
  `CHANNELS_REFUSE_*` codes on pre-call refusals, and emit sanitized `channels.refusal_text` before
  `outcall.result`.
- `editorial.posting_ask` and `editorial.posting_view` serve the `posting` MCP tool family (`waiting`, `show`,
  `edit`, `approve`, `approve_period`, `reject`, `withdraw`, `schedule`, `where`, `alerts`, `waiting_all`, `clear`), and
  `editorial.posting_compose` serves its `compose`;
  `call.unwrap_7` forwards
  routed `call.request_7` envelopes to `editorial.call_asked`, and `declare.rows` emits the tool rows of
  `posting_editorial_tools_table` (`src/posting_system_tables.c`). Family and action rows are Front's alone.
- `assist.desk_jobs` and `assist.manual` bind slot 0 to `editorial.pub_due`, read `posting.content` for the
  approved hash, and open desk jobs or manual packs on `assist.clock.tick`.
- `assist.desk_ask` answers the desk's `desk_claim`, `desk_report`, and `desk_renew` actions under family
  `posting`; `assist`'s `call.unwrap_7` forwards routed `call.request_7` envelopes to `assist.call_asked`, and
  `assist`'s `declare.rows` emits the rows of `posting_assist_tools_table`.

## Tests

- `tests/posting_system_test.c` — declaration and budgets by value, strict and bench plan builds, step bounds,
  every allowed move and every refused move of the Post and Publication state tables.
- `walks/tests/posting_claims_test.c` — what the posts pages say, compared with what then happens: after each story of the walk kit and of the lost
  server the time runs on, and every sentence of the page and of the lists has to hold. A sentence that may be wrong stands in `CLAIMS_EXCUSES` with its reason.
- `tests/posting_flow_test.c` — drafting, approval, scheduling, simulated ticks, overdue, and restart refolds.
- `tests/posting_token_system_test.c` — the Google channel fetches its token: the post, a change meanwhile, a side that is down,
  a restart, a lost answer, and the alert for each wrong key.
- `tests/posting_watch_system_test.c` — the later look at a live Google post: it fetches its token after a restart, a rejected
  draft leaves it watched, a withdrawal ends the watch also with a newer draft, and a refused or lost deletion keeps its own
  alert until a person settles it.
- `tests/posting_drafting_test.c` — routed calendar events, stale vs refreshed drafts, withdraw and attention.
- `tests/posting_e2e_api_test.c` — end-to-end API flows with scripted answers: `telegram` live (+ restart),
  switch off (+ restart), rate limit 429 (+ restart), content refusal reaching a person with far-side words,
  unknown outcome on `record_only` escalating without repeat, and two-step `instagram`.
- `tests/posting_instagram_e2e_test.c` — carousel and publishing-limit flows plus story two-step publish and
  zero/many-image story refusal with `pub_attention` alerts.
- `tests/posting_e2e_assist_test.c` — desk job opened/claimed/reported live, manual pack/link recorded live, and
  watcher reporting a live `facebook` post gone (`channels.gone` + `channels.alert(POST_GONE)`).
- `tests/posting_tool_system_test.c` — end-to-end `posting` tool flows: `waiting`, `show` (blob reference, no
  inline text), `edit` (blob hash check), `approve`, `approve_period`, refusals, `where`, `withdraw`, and
  text-is-data.
- `tests/posting_tool_rows_test.c` — the declared tool rows are valid, in order and fit one application, and no
  `declare.rows` of posting holds a family or an action: those texts stand once, in Front's table.
- `tests/posting_args_served_test.c` — every setup action of the owner accepts exactly the arguments its served schema
  names, `rule_set` for each kind. `tests/posting_args_kit.c` checks the same names for each accepted call of the
  tool, desk and compose system tests. An argument that no such call gives is not seen.
- `tests/posting_desk_system_test.c` — end-to-end desk actions: empty claim, claim by reference, renew, report
  live, repeated report idempotency, report stopped moving to `waits_person`, lease expiry moving to `unknown`
  and refusing old lease, cross-action caller isolation, and non-desk caller refusals.
- `tests/posting_desk_check_system_test.c` — the desk's standing table: the post is withdrawn, its event cancelled, moved or
  removed, or the channel halted between claim and renew, renew and blob, and blob and report, at once and after a restart.
- `tests/posting_setup_system_test.c` — owner-only setup actions from an empty system: combined tool tables and
  single-module dispatch for every action index, non-owner refusals, draft-to-approve after setup, switch ON/OFF
  prerequisites and reactor effect, restart replay, and blob reply for long `setup_show`.
- `tests/posting_alerts_system_test.c` — manual failure and draft alerts raised and closed, and replay rebuilding
  the same alert table.
- `tests/posting_gone_system_test.c` — a live post, two clean absent checks, its `pub_marks` gone mark, `where`
  showing it while the publication stays live, no resend on due paths, restart and replay, and the gone alert
  closed by a person withdraw.
- `tests/posting_no_number_test.c` — a live post without a known number and a new text: `approve` is refused until the
  number is given, then the text is put there by hand and no call leaves; a withdrawn post says how to go on until the second `withdraw`; a message deleted by hand is followed by one new post, and an alert is open all the while.
- `tests/posting_follow_system_test.c` — end-to-end live edit via `CAN_EDIT`/`remote_id`, story change attention
  without follow edit, unsupported edit alert and new publication, cancel delete success on 404, cancel without
  delete alert and alert clear via withdraw, person withdraw delete, unknown outcome never repeated, and restart
  replay preserving unknown without resend.
- `tests/posting_follow_carousel_test.c` — editing a live carousel publication on a two-step channel keeps the
  carousel intact, reports the refused edit as a follow failure alert, and sends no new story calls.
- `tests/posting_follow_held_test.c` — an edit and the weekly batch do not wait for each other, and an edit on a desk
  site with an open person stop raises a manual follow alert alongside the desk stop without a call.
- `tests/posting_batch_hold_test.c` — approve and schedule calls with the weekly batch on: a held post stays held, a time
  from a person leaves the batch, late approvals never go out at once, and a changed rule moves no planned time.
- `tests/posting_line_system_test.c` — a full `outcall.queue` of 16 calls for the five services goes in order over a
  restart, none lost or sent twice.
- `tests/posting_week_batch_test.c` — weekly batch rules through the system: held posts wait for blocking drafts,
  liveness release at the lead deadline raises `week_batch_incomplete`, and the view shows held rows.
- `tests/posting_person_system_test.c` — a desk stop keyed per site and reason, `where` and `waiting_all` showing
  it, the approver `clear` action closing it, and replay rebuilding the same alert table.
- `tests/posting_ends_system_test.c` — every answer of the far side to a send, check, container, publish, edit and
  delete call, for each outcome class; the queue and the publications agree after it, after a switch-on and a restart.
- `tests/posting_duplicate_system_test.c` — a page that calls a send a duplicate: our own first post is found and is live, a post by hand or an empty list
  is left to a person, and a true refusal stays one.
- `tests/posting_down_answer_system_test.c` — an answer 5xx that names the key, a limit or the content: the publish step and the message
  leave once, also after a person switched the channel on, and `alerts` asks to look first.
- `tests/posting_missed_system_test.c` — a post that missed its time or was refused as too late: the alert, `show`, `waiting`
  and `waiting_all`, planned again by a person over restarts with exactly one message, withdrawn, and a channel switched off.
- `tests/posting_moved_look_system_test.c` — Google, Facebook and Instagram after the route got another destination: a look at the new place
  proves nothing, waiting calls stay, and an answer from another place or about another post is unclear.
- `tests/posting_moved_system_test.c` — a live message whose channel got another destination, or can no longer delete: no call goes out and
  the alert leads a person to the end.
- `tests/posting_other_service_system_test.c` — a container is ready and the channel gets another service: that service sends the whole post once.
- `tests/posting_sent_place_test.c` — the place a message went to: a send with a lost answer names the old destination and does not go again
  elsewhere, a new post after `not_online` goes to the new one, and a destination that was changed back counts as the old one.
- `tests/posting_message_rule_test.c` — two tables of eight rows, for the deletion and for the change of a live message: can the channel do
  it, does the route still name the same place, did a person type the number. One row sends a call; in the other seven no call leaves and
  Simple says that it has done nothing.
- `tests/posting_refused_system_test.c` — the channel refuses to change or delete a live message (403): the channel goes on, the alert and
  `show` name the step, `withdraw` asks once more, and `resolve` "online" closes a refused change only.
- `tests/posting_way_out_system_test.c` — every state in which a person is asked has a named step that leads out of it.
- `tests/posting_unhalt_system_test.c` — a stopped channel started by a person: the waiting post, the words, the alert,
  withdrawing and rescheduling while stopped, and restart.
- `tests/posting_compose_system_test.c` — `compose` to one send request, the key refused at every later stage and after
  a restart, a route without kinds, the destination, and drafts kept or made stale by settings.
- `tests/posting_keys_system_test.c` — the key list for an owner and for staff, the functions for drivers, the rule table against the list, two replays with the
  same state and answer, and a marked value from a real key book that is in no answer and not in the raw log.
- `tests/posting_viber_system_test.c` — text and picture Viber calls reach a simulated far side with the expanded
  token header and body, no token byte is in the raw log or any state, and an unknown outcome is not retried
  across a restart.

## For drivers

`posting_key_owner(system, email)`, `posting_key_change(system, number)` and `posting_key_page(system)` read the state of the system that they are given (`&posting_system`, or the one that runs in its place) on
the host's thread: the person number of the active owner with an e-mail (0 before owners are known), the number of the last folded
change of a key (0 when there is none), and the last folded address of the key page (empty when the page is off).
`posting_key_rules(count)` gives the constant table of the keys that the list shows, for the page that sets them; it holds no value.

## Application tool table and routing

- Route Venue `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` to `posting.foreign`.
- Route `channels.call_reply` and `channels.declare_row` to the front/MCP endpoint.
- Add `posting_setup`, `chan_setup`, and `desk_setup` tool rows, plus `posting_alerts`, `posting_waiting_all`,
  `posting_clear`, `posting_compose`, `posting_resolve` and `posting_keys` (42 active tools across 3 tools-only subsystem tables: `editorial` tools 0..23, `channels`
  tools 0..4, `assist` tools 0..12; families and actions live in `front`). `posting_status` reports each channel's mode,
  switch, halt reason, last success time and far-side id, and last failure time, class and reason.
- Secrets stay in the host secrets store (`lib/drv/secrets`), never in tool arguments.

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `posting_rows.h` holds the tables, `posting_states.h` and `posting_states.c` the states: one struct,
`posting_memory`, the only writable data of the package. `posting_system.c` is the form that is linked into a program; `posting_file.c` has the same
rows with every `state` empty, for a host that gives the memory (`lib/rt/evgraft`). A new instance is a row in `posting_rows.h` and a member
in `posting_states.h`. There is no `simple_system` here: the file that a program opens is made by the application.

`tests/posting_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told.

`src/posting_key_states.c` finds the states for the key page by the places `POSTING_..._AT` of `posting_system.h`.
`tests/posting_places_test.c`: in both forms the module at each of these places is the one that is meant; put a row in before it and count the place anew.
