# posting.system

The system declaration of `posting`, system 7 of Simple.
It declares subsystems `editorial` (slot 1), `channels` (slot 2), and `assist` (slot 4), plus the shared
content selector `posting.content`. No application links `posting_system` yet.

| Part | Content |
|---|---|
| shared (1) | `posting.content` (`posting_content_module`, folding editorial facts/settings and mirrored calendar facts) |
| subsystem `editorial` (slot 1) | `posts`, `publications`, `schedule`, `editorial_rules`, `drafting`, `posting_ask`, `posting_view`, `declare.rows`, `call.unwrap_7`, `posting_setup` (10 instances; catalog `posting.editorial`, 59 entries, libraries `clock`, `call`, `declare`, `io`) |
| subsystem `channels` (slot 2) | `chan_sync`, `chan_watch`, `outcall.queue`, `telegram`, `viber_request`, `viber_parse`, `facebook`, `instagram_request`, `instagram_parse`, `gbp`, `chan_setup`, `declare.rows`, `call.unwrap_7` (13 instances; catalog `posting.channels`, 26 entries, libraries `clock`, `outcall`, `io`, `call`, `declare`) |
| subsystem `assist` (slot 4) | `desk_jobs`, `manual`, `desk_ask`, `declare.rows`, `call.unwrap_7`, `desk_setup` (6 instances; catalog `posting.assist`, 21 entries, libraries `clock`, `call`, `declare`) |
| foreign catalog | `posting.foreign` (7 Venue `calendar` facts, `call.request_7`, `endpoints.verdict`, 4 Venue `people` facts: 13 total) |
| inputs (47) | 31 `editorial.*`, 6 `channels.*`, 10 `assist.*` (kept for existing fixture tests; operator writes go through setup actions) |
| outlets (14) | `editorial.clock.wake`, `channels.clock.wake`, `channels.outcall.request`, `channels.alert`, `assist.manual_alerted`, `assist.clock.wake`, `editorial.call_reply`, `editorial.declare_row`, `editorial.io_blob_part`, `editorial.io_blob_close`, `assist.call_reply`, `assist.declare_row`, `channels.call_reply`, `channels.declare_row` |
| budgets | `step_bytes` 4,194,304, `inbox_bytes` 65,536, `inbox_inputs` 8 |

## Wiring

Cross-subsystem reactions follow the `evwire` wake-exception pattern: each receiver folds the foreign
subsystem's event into a bounded queue and posts its own subsystem's `clock.wake`, then drains on its own
`clock.tick`.

- `editorial.publications` binds slots 0..10 to `channels.started`, `channels.ended`, `channels.alert`,
  `channels.refusal_text` (fold only), `assist.job_opened` (fold only), `assist.job_claimed`,
  `assist.lease_expired`, `assist.job_reported`, `assist.manual_opened`, `assist.manual_link_recorded`, and
  `assist.manual_closed`.
- `channels.sync` binds slots 0..2 to `editorial.pub_due`, `editorial.channel_desc`, and `editorial.channel_set`,
  emitting `channels.started`, `channels.ended`, `channels.alert`, and `outcall.want` to `posting`'s
  `outcall.queue` (initialized with `.blobs.system = 7`).
- `channels.watch` binds slots 0..5 to `editorial.pub_live`, `editorial.pub_failed`, `editorial.post_withdrawn`,
  `editorial.pub_due`, `editorial.channel_desc`, and `editorial.channel_set`.
- All five codecs (`telegram`, `viber`, `facebook`, `instagram`, `gbp`) read `posting.content`, return shared
  `CHANNELS_REFUSE_*` codes on pre-call refusals, and emit sanitized `channels.refusal_text` before
  `outcall.result`.
- `editorial.posting_ask` and `editorial.posting_view` serve the `posting` MCP tool family (`waiting`, `show`,
  `edit`, `approve`, `approve_period`, `reject`, `withdraw`, `schedule`, `where`); `call.unwrap_7` forwards
  routed `call.request_7` envelopes to `editorial.call_asked`, and `declare.rows` emits `posting_tool_rows`.
- `assist.desk_jobs` and `assist.manual` bind slot 0 to `editorial.pub_due`, read `posting.content` for the
  approved hash, and open desk jobs or manual packs on `assist.clock.tick`.
- `assist.desk_ask` answers the desk's `desk_claim`, `desk_report`, and `desk_renew` actions under family
  `posting`; `assist`'s `call.unwrap_7` forwards routed `call.request_7` envelopes to `assist.call_asked`, and
  `assist`'s `declare.rows` emits `assist_desk_tool_rows`.

## Tests

- `tests/posting_system_test.c` — declaration and budgets by value, strict and bench plan builds, step bounds,
  every allowed move and every refused move of the Post and Publication state tables.
- `tests/posting_flow_test.c` — drafting, approval, scheduling, simulated ticks, overdue, and restart refolds.
- `tests/posting_drafting_test.c` — routed calendar events, stale vs refreshed drafts, withdraw and attention.
- `tests/posting_e2e_api_test.c` — end-to-end API flows with scripted answers: `telegram` live (+ restart),
  switch off (+ restart), rate limit 429 (+ restart), content refusal reaching a person with far-side words,
  unknown outcome on `record_only` escalating without repeat, and two-step `instagram`.
- `tests/posting_e2e_assist_test.c` — desk job opened/claimed/reported live, manual pack/link recorded live, and
  watcher reporting a live `facebook` post gone (`channels.gone` + `channels.alert(POST_GONE)`).
- `tests/posting_tool_system_test.c` — end-to-end `posting` tool flows: `waiting`, `show` (blob reference, no
  inline text), `edit` (blob hash check), `approve`, `approve_period`, refusals, `where`, `withdraw`, and
  text-is-data.
- `tests/posting_desk_system_test.c` — end-to-end desk actions: empty claim, claim by reference, renew, report
  live, repeated report idempotency, report stopped moving to `waits_person`, lease expiry moving to `unknown`
  and refusing old lease, cross-action caller isolation, and non-desk caller refusals.
- `tests/posting_setup_system_test.c` — owner-only setup actions from an empty system: combined tool tables and
  single-module dispatch for every action index, non-owner refusals, draft-to-approve after setup, switch ON/OFF
  prerequisites and reactor effect, restart replay, and blob reply for long `setup_show`.

## Application tool table and routing

- Route Venue `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` to `posting.foreign`.
- Route `channels.call_reply` and `channels.declare_row` to the front/MCP endpoint.
- Add `posting_setup`, `chan_setup`, and `desk_setup` tool rows (30 active actions across 3 subsystem tables:
  `editorial` tools 0..8 and 10..19 with slot 9 and 20..21 empty, `channels` tools 0..2, `assist` tools 0..2 and
  4..8 with slot 3 empty).
- Secrets stay in the host secrets store (`lib/drv/secrets`), never in tool arguments.
