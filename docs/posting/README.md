# Posting design notes

The posting work lets Simple announce a venue's calendar events on outside channels without changing calendar state.
Every draft is built from mirrored calendar content and public image references, never from stored image bytes.
Nothing is published until a person approves the exact draft revision and its content hash.
Channels with an official API publish through outgoing calls, while manual channels produce operator packs and sites
without an API run through a separate workstation desk driven only over QMP.
The notes below cover the design and operation; the posting, desk, inbox, desk-app, tool, and library packages are listed at the end.

## Reading order

1. [records.md](records.md) — vocabulary, catalog sketches, post and publication states, routing, identity, layout, and capacities.
2. [content.md](content.md) — calendar event content fields, public image references, cut-field rules, and selectors.
3. [channels.md](channels.md) — channel descriptors, limits, outcome classes, manual packs, and adding a channel.
4. [desk.md](desk.md) — workstation desk boundary, kiosk, guest network, stop rules, and failure recovery.
5. [playbooks.md](playbooks.md) — playbook format, screen checks, closed model contract, run states, and loader refusals.
6. [reading.md](reading.md) — inbound message data classes, retention, reader/actor split, and system placement.
7. [publish.md](publish.md) — publish effect, unknown outcomes, rate limits, edits/deletes, and cutover rule.
8. [token-refresh.md](token-refresh.md) — token capture and passages in the HTTPS driver.
9. [verifier-options.md](verifier-options.md) — verifier deployment options, work independent of the choice, and owner questions.
10. [image-facts.md](image-facts.md) — image fact needs, options, approval hash effects, and owner questions.
11. [operate.md](operate.md) — operator guide for posting, the desk, and the inbox as built today.
12. [rollback.md](rollback.md) — which older builds must never run again while a channel is on, and why.

## Glossary

| Term | Where defined |
|---|---|
| Post | [records.md](records.md) §1 |
| Publication | [records.md](records.md) §1 |
| Channel | [records.md](records.md) §1, [channels.md](channels.md) §1 |
| Descriptor | [channels.md](channels.md) §1 |
| Outcome class | [channels.md](channels.md) §3 |
| Desk | [desk.md](desk.md) (intro, §1) |
| Playbook | [playbooks.md](playbooks.md) §1 |
| Job | [records.md](records.md) §3, [desk.md](desk.md) §7 |
| Evidence | [desk.md](desk.md) §1, §7 |
| Inbound message | [reading.md](reading.md) §1, §2 |

## Merged packages

| Package | Role |
|---|---|
| `systems/posting/editorial/catalog` | 73-entry `posting.editorial` catalog (kinds 4096..4168), lock file, and tests |
| `systems/posting/editorial/posts` | `editorial.posts` state machine, content hash, transitions, and approval checks |
| `systems/posting/editorial/publications` | `editorial.publications` state machine, `pub_id` key, transition checks, and desk content check |
| `systems/posting/editorial/pub_marks` | `editorial.pub_marks` gone marks folded from `channels.gone` |
| `systems/posting/editorial/pub_follow` | live-post follow actions, edit/delete commands, alerts, and sticky marks |
| `systems/posting/editorial/schedule` | `editorial.schedule` due-time scheduling, clock wakes, missed-window handling, and batch skip |
| `systems/posting/editorial/editorial_rules` | `editorial.rules` local time, cadence, quiet dates, restricted terms, and price checks |
| `systems/posting/editorial/drafting` | calendar-event driven post drafting, refresh, stale, withdraw, and attention facts |
| `systems/posting/editorial/posting_ask` | `posting` MCP tool handler (waiting, show, edit, approve, reject, withdraw, schedule, where, alerts, clear) |
| `systems/posting/editorial/posting_alerts` | bounded `posting_alerts` open-alert list, severities, closing events, and alert views |
| `systems/posting/editorial/posting_groups` | counts and lines of the groups in the `waiting_all` answer |
| `systems/posting/editorial/posting_facts` | what the `posting` answers say about one post, publication or alert from the read tables; keeps the last message summary |
| `systems/posting/editorial/need_words` | what a post needs from a person: the reason, the action and the step in words |
| `systems/posting/editorial/posting_order` | the order of rows in long lists: by event, then by time |
| `systems/posting/editorial/posting_view` | renders `editorial.posting_answered` into `call.reply` or blob references |
| `systems/posting/editorial/posting_setup` | owner-only editorial setup actions (`posting_setup`), validation, audit, and show |
| `systems/posting/editorial/week_batch` | weekly batch hold/release per channel, liveness release, and incomplete alerts |
| `systems/posting/editorial/form_setup` | `posting_rule_set` dispatch for `week_batch_add`, `week_batch_remove`, `route_story`, `route_form`, `image_form`, and `test_account` |
| `systems/posting/editorial/posting_watch` | `alerts` and `where` answers split from `posting_view` |
| `systems/posting/editorial/posting_reply_pages` | shared routing, reply, blob, and paging helpers for `posting_view` and `posting_watch` |
| `systems/posting/editorial/notices` | which open alerts a message tells, when it goes (at once, daily, quiet hours), its text, and what was told |
| `systems/posting/editorial/notice_setup` | `posting_rule_set` dispatch for `notices`: shows the next message, sets its times, the staff chat and the switch |
| `systems/posting/editorial/staff_chat` | the number of the staff chat, and whether posts go out in it |
| `systems/posting/channels/notice_send` | sends one message to the staff chat, once, and says how it ended |
| `systems/posting/editorial/editorial_follow` | header-only live-post follow event vocabulary, layouts, and limits |
| `systems/posting/editorial/editorial_inputs` | header-only editorial entry structs, sizes, and shared scope/identity constants |
| `systems/posting/editorial/posting_content_shape` | formatter adapter picking images, title, and text from `posting.content` views with `lib/fmt/post` |
| `systems/posting/channels/catalog` | 39-entry `posting.channels` catalog (kinds 8192..8230), lock file, codec contract, and tests |
| `systems/posting/channels/chan_picture` | `channels.picture`: asks the picture store whether a file was replaced since the yes |
| `systems/posting/channels/chan_sends` | `channels.sends`: when the first send of a publication began |
| `systems/posting/channels/chan_sync` | `channels.sync` reactor, cutover switch, retries, refresh, carousels, quota, and follow ops |
| `systems/posting/channels/chan_sync_base` | stateless `channels.sync` queue, backoff, and lookup helpers |
| `systems/posting/channels/chan_watch` | `channels.watch` read-back watcher, two-absent gone mark, and rejected-after tracking |
| `systems/posting/channels/chan_setup` | owner-only channel setup (`chan_setup`) actions, switch, status, validation, and audit |
| `systems/posting/channels/chan_keys` | which outside-service keys are set, by whom and when, and the owner-only `posting_keys` list; never a value |
| `systems/posting/channels/telegram` | Telegram Bot API request codec and answer parser (`service` 1) |
| `systems/posting/channels/viber` | Viber Channels Post API request codec and answer parser (`service` 2, `X-Viber-Auth-Token` header) |
| `systems/posting/channels/gbp` | Google Business Profile local event request codec and parser (`service` 3) |
| `systems/posting/channels/facebook` | Facebook Pages Graph API request codec and parser (`service` 4) |
| `systems/posting/channels/instagram` | Instagram Graph API two-step, carousel, story, and quota codec and parser (`service` 5) |
| `systems/posting/assist/catalog` | 26-entry `posting.assist` catalog (kinds 16384..16409), lock file, and desk tool rows |
| `systems/posting/assist/manual` | `assist.manual` manual packs, checklist codes, link recording, and close handling |
| `systems/posting/assist/manual_ask` | `posting_manual_*` tool handler (list, pack, posted, skip) with role checks and audit |
| `systems/posting/assist/desk_jobs` | `assist.desk_jobs` desk job queue, leases, playbook binding, reports, and expiry |
| `systems/posting/assist/desk_ask` | posting desk actions (`desk_claim`, `desk_report`, `desk_renew`, `desk_blob`) with allow-list and audit |
| `systems/posting/assist/posting_content_desk` | what `assist.desk_ask` needs of one publication, read from `posting.content` |
| `systems/posting/assist/desk_setup` | owner-only desk setup actions (`desk_setup`), playbook/caller/site/lease settings, and audit |
| `systems/posting/foreign` | 13-entry `posting.foreign` catalog (7 calendar, `call.request_7`, `endpoints.verdict`, 4 people), lock |
| `systems/posting/shared/posting_content` | shared `posting.content` selector folding editorial facts and mirrored calendar content |
| `systems/posting/shared/posting_channel_mode` | which mode of a channel counts when its setting and its descriptor differ |
| `systems/posting/shared/posting_desk_json` | compact desk JSON field builder and typeability checker (`posting_desk_json`) |
| `systems/posting/shared/posting_halt` | the words for a stopped channel and the step that puts it right |
| `systems/posting/shared/posting_keys` | constant table of the outside-service keys: number, name, form, allowed hosts, test or live |
| `systems/posting/shared/posting_media` | carousel state, quota helpers, outcall outcome classification, and parsing helpers |
| `systems/posting/shared/posting_picture_ask` | the address, the date and the judge of the question about a replaced picture |
| `systems/posting/shared/posting_picture_form` | which picture a service takes, judged by the address: the ending (Viber) and the formats each service documents |
| `systems/posting/shared/posting_last_look` | whether a post that was handed over may still leave: the switch, the late limit, a day made quiet |
| `systems/posting/shared/posting_missed` | how late a new post may still be sent: one limit, one default, one comparison |
| `systems/posting/shared/posting_phase` | whether an event is ahead, has begun or is over |
| `systems/posting/shared/posting_pub_derive` | shared publication key, hash index, view builders, and helpers |
| `systems/posting/shared/posting_pub_rules` | publication reason texts, catalog reason map, and transition rules |
| `systems/posting/shared/posting_roles` | the table of who may read and who may edit posts |
| `systems/posting/shared/posting_route` | the routes, the places they name, and which of them holds for a post |
| `systems/posting/shared/posting_send_check` | whether a post may go out now, as a new message or as a change, and what is in the way |
| `systems/posting/shared/posting_stops` | from when to when each channel was switched off or stopped |
| `systems/posting/shared/posting_utf8` | bounded UTF-8 prefix length helper |
| `systems/posting/channels/chan_whose` | whose the id of a listed post is: ours, another publication's, or not known |
| `systems/posting/system` | `posting_system` composition root (system 7): `editorial`, `channels`, `assist`, shared content, tests |
| `systems/desk/guest/catalog` | 55-entry `desk.guest` catalog (kinds 4096..4150), lock file, and tests |
| `systems/desk/guest/console_lock` | console lockout, probe silence timeout, rest countdown, landmark check gate, and unlock |
| `systems/desk/guest/guest_gate` | fail-closed guest driver border gate and guest launch argument forwarding |
| `systems/desk/guest/guest_launch` | stateless QEMU guest argument list builder from validated settings |
| `systems/desk/guest/input` | one-step pointer moves, UTF-8/blob-key typing at one pace, refused chords, caps |
| `systems/desk/guest/screen` | display size, frame capture lifecycle, 64-frame history ring, and coordinate mapping |
| `systems/desk/shared/club_calls_parse` | stateless parser for club MCP JSON-RPC answers and pure integer helpers |
| `systems/desk/work/catalog` | 96-entry `desk.work` catalog (kinds 8192..8287), lock file, and tests |
| `systems/desk/work/catalog_bridge` | header-only bridge and seam event kinds, layouts, and limit constants |
| `systems/desk/work/catalog_club` | header-only kinds, layouts and limits of the events about the club's jobs and reports |
| `systems/desk/work/catalog_page` | header-only kinds, sizes and layouts of a page run's events: numbers and hashes only |
| `systems/desk/work/run` | playbook run state machine, step walk, caps, gate check, bound content input, and restart handling |
| `systems/desk/work/page_run` | walks a format 2 plan on a page the reader sees: one question at a time, any other answer is a stop |
| `systems/desk/work/run_rules` | stateless step/key/field rules, playbook validation, tick math, and packing helpers |
| `systems/desk/work/verify` | preview check, submit gate, prepare-only/dry-run, read-back, and verifier timeout |
| `systems/desk/work/verify_answer` | stateless verifier answer JSON parser to closed answer codes |
| `systems/desk/work/verify_question` | stateless verifier question JSON builder |
| `systems/desk/work/verify_client` | verifier client over `outcall.queue` service 3 behind a codec table (no production codec) |
| `systems/desk/work/evidence` | per-run frame/exchange index, `short`/`keep` retention classes, sweep, and blob fate |
| `systems/desk/work/site_rest` | per-site rest deadlines, UTC working hours, enable/disable, person-needed items, and clears |
| `systems/desk/work/club_calls` | club MCP client for claim/report/renew over `outcall.queue`, fail detail, and wakes |
| `systems/desk/work/content_bind` | fetches, verifies, and binds approved job text/media blobs via `outcall.queue` service 2 (`desk_blob`) |
| `systems/desk/work/landmark_check` | bridged console landmark capture, verifier question, answer, timeout, and cancellation |
| `systems/desk/system` | `desk_system` composition root (system 8): `guest`, `work`, bridge seam, initial locks, and tests |
| `systems/inbox/foreign` | 7-entry `inbox.foreign` catalog (`call.request_8`, `endpoints.verdict`, 5 `people.*`), lock, tests |
| `systems/inbox/mail/catalog` | 59-entry `inbox.mail` catalog (kinds 4096..4154), lock file, 19 tool rows, and tests |
| `systems/inbox/mail/messages` | `mail.messages` messages, threads, retention sweep, eviction, and blob fate |
| `systems/inbox/mail/replies` | `mail.replies` drafts, disclosure flag, answer windows, approvals, and sender outcomes |
| `systems/inbox/mail/inbox_view` | roles, grants, erased tombstones, read audit, inline/blob answers, and reply rendering |
| `systems/inbox/mail/inbox_ask` | person `inbox_*` tool handler (waiting, get, seen, dismiss, drafts, replies) with zero oracle |
| `systems/inbox/mail/inbox_setup` | owner-only inbox setup, grants, windows, retention, erase thread, audit, and overrides |
| `systems/inbox/mail/mail_actor` | outbound reply gatekeeper rechecking state, windows, disclosure, and recipient blobs |
| `systems/inbox/mail/mail_link` | owner-only explicit thread-to-person link/unlink tools and audit |
| `systems/inbox/sources/catalog` | 49-entry `inbox.sources` catalog (kinds 8192..8240), lock file, 6 submit tool rows, tests |
| `systems/inbox/sources/telegram_in` | Telegram Bot API inbound poller, request codec, parser, and spans |
| `systems/inbox/sources/telegram_send` | Telegram Bot API reply sender using `outcall.request_blobs` and parser |
| `systems/inbox/sources/reviews_in` | business profile reviews poller, paging, token refresh, and parser |
| `systems/inbox/sources/reviews_send` | business profile review reply sender using `outcall.request_blobs` and parser |
| `systems/inbox/sources/reviews_shared` | stateless review id path-segment validation and name extraction helpers |
| `systems/inbox/sources/hooks_in` | Page/Instagram webhook JSON parser, dedup, windows, and recipient blob refs |
| `systems/inbox/sources/hooks_send` | Page comment and Page direct message reply sender using `outcall.request_blobs` and parser |
| `systems/inbox/sources/submit_ask` | digest-only `inbox_submit` and `inbox_known` tool handler, dedup, rate limits, and audit |
| `systems/inbox/sources/sources_setup` | owner-only source/caller settings setup tools, validation, and audit |
| `systems/inbox/system` | `inbox_system` composition root (system 8): `mail`, `sources`, `inbox_blob_fate`, tests |
| `apps/desk/app` | desk application composition: driver loop, bridge table, coordinate/key maps, external input gate, replay |
| `apps/desk/ctl_cfg` | pure desk parsers/validators, playbook/read-back converters, and path helpers |
| `apps/desk/guest_cfg` | the guest's settings, from the settings file to the guest launch settings |
| `apps/desk/ctl` | desk settings applier, spool control processor, status renderer/reader, and observer |
| `apps/desk/root` | desk CLI parser/validator, POSIX world, `desk_worker` binary, QMP/HTTPS/clock wiring, and end-to-end tests |
| `apps/club/app` | club application posting wiring: `posting_system`, posting routes/tool tables/alerts/setup, and posting tests |
| `lib/fmt/playbook` | Canonical playbook parser, validator, writer, and SHA-256 hasher |
| `lib/io/qmp` | Non-blocking Unix-socket QMP client port and line/codec helpers |
| `lib/sim/qmpsim` | Simulated QMP peer behind `qmp_port` |
| `tools/postshadow` | Read-only shadow comparison tool for posting drafts against exports |
| `tools/deskimage` | C tool: `nftables`, `dnsmasq`, and refused-counter generator from canonical playbooks |
| `tools/deskimage/base` | stateless text, hostname, address, and error-message helpers for `deskimage` |
| `systems/venue/calendar/catalog` | 32-entry `venue.calendar` catalog (kinds 4096..4127, content 4121..4127), lock, 4 tool rows |
| `systems/venue/shared/venue_calendar_content` | 512-slot `venue.calendar_content` selector (12,144,648 bytes), 16 tickets/images per event |
| `systems/venue/calendar/calendar_view` | calendar and `get_event_content` view handlers for `calendar.answered` / `content_answered` |
