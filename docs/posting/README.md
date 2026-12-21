# Posting design notes

The posting work lets Simple announce a venue's calendar events on outside channels without changing calendar state.
Every draft is built from mirrored calendar content and public image references, never from stored image bytes.
Nothing is published until a person approves the exact draft revision and its content hash.
Channels with an official API publish through outgoing calls, while manual channels produce operator packs and sites
without an API run through a separate workstation desk driven only over QMP.
Eight notes below cover the design; parts of `systems/posting`, `systems/desk`, and `systems/inbox` are merged.

## Reading order

1. [records.md](records.md) — vocabulary, catalog sketches, post and publication states, routing, identity, layout, and capacities.
2. [content.md](content.md) — calendar event content fields, public image references, cut-field rules, and selectors.
3. [channels.md](channels.md) — channel descriptors, limits, outcome classes, manual packs, and adding a channel.
4. [desk.md](desk.md) — workstation desk boundary, kiosk, guest network, stop rules, and failure recovery.
5. [playbooks.md](playbooks.md) — playbook format, screen checks, closed model contract, run states, and loader refusals.
6. [reading.md](reading.md) — inbound message data classes, retention, reader/actor split, and system placement.
7. [publish.md](publish.md) — publish effect, unknown outcomes, rate limits, edits/deletes, and cutover rule.
8. [token-refresh.md](token-refresh.md) — token capture and passages in the HTTPS driver.
9. [operate.md](operate.md) — operator guide for posting, the desk, and the inbox as built today.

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
| `systems/posting/editorial/catalog` | 43-entry `posting.editorial` catalog (kinds 4096..4138), lock file, and tests |
| `systems/posting/editorial/posts` | `editorial.posts` state machine, content hash, and approval checks |
| `systems/posting/editorial/publications` | `editorial.publications` state machine, `pub_id` key, and transition checks |
| `systems/posting/editorial/schedule` | `editorial.schedule` due-time scheduling, clock wakes, and missed-window handling |
| `systems/posting/editorial/editorial_rules` | `editorial.rules` local time, cadence, restricted terms, and price checks |
| `systems/posting/channels/catalog` | 30-entry `posting.channels` catalog (kinds 8192..8221) and codec contract |
| `systems/posting/channels/chan_sync` | `channels.sync` reactor, cutover switch, retries, and unknown handling |
| `systems/posting/channels/chan_watch` | `channels.watch` read-back watcher for `listing` channels |
| `systems/posting/channels/telegram` | Telegram Bot API request codec and answer parser (`service` 1) |
| `systems/posting/channels/viber` | Viber Channels Post API request codec and answer parser (`service` 2) |
| `systems/posting/channels/gbp` | Google Business Profile local event request codec and parser (`service` 3) |
| `systems/posting/channels/facebook` | Facebook Pages Graph API request codec and parser (`service` 4) |
| `systems/posting/channels/instagram` | Instagram Graph API two-step request codec and parser (`service` 5) |
| `systems/posting/assist/catalog` | 10-entry `posting.assist` catalog (kinds 16384..16393) and lock file |
| `systems/posting/assist/manual` | `assist.manual` operator packs, checklist codes, and link recording |
| `systems/posting/assist/desk_jobs` | `assist.desk_jobs` desk job queue, leases, playbook binding, and reports |
| `systems/posting/system` | `posting_system` composition root (system 7; wires `editorial` only) |
| `systems/desk/guest/catalog` | 28-entry `desk.guest` catalog (kinds 4096..4123) and lock file |
| `systems/desk/guest/console_lock` | `guest.console_lock` lockout, rest timer, and landmark unlock gate |
| `systems/desk/guest/input` | `guest.input` pointer paths, UTF-8 typing, refused chords, and daily caps |
| `systems/desk/guest/screen` | `guest.screen` frame capture lifecycle, ring buffer, and coordinate mapping |
| `systems/desk/work/catalog` | 31-entry `desk.work` catalog (kinds 8192..8222) and lock file |
| `systems/desk/work/run` | `work.run` step walk state machine, caps, gate check, and restart handling |
| `systems/desk/work/verify` | `work.verify` preview check, submit gate, prepare-only/dry-run, and read-back |
| `systems/desk/work/evidence` | `work.evidence` run index, `short`/`keep` retention classes, and sweep |
| `systems/desk/work/site_rest` | `work.site_rest` per-site rest deadlines, UTC working hours, and clears |
| `systems/inbox/mail/catalog` | 33-entry `inbox.mail` catalog (kinds 4096..4128) and lock file |
| `systems/inbox/mail/messages` | `mail.messages` messages, threads, retention sweep, eviction, and blob fate |
| `systems/inbox/mail/replies` | `mail.replies` drafts, disclosure flag, answer windows, and approvals |
| `systems/inbox/sources/catalog` | 25-entry `inbox.sources` catalog (kinds 8192..8216) and lock file |
| `systems/inbox/sources/telegram_in` | `sources.telegram_in` Telegram Bot API inbound poller and span emitter |
| `systems/inbox/sources/reviews_in` | `sources.reviews_in` business profile reviews poller with token refresh |
| `systems/inbox/system` | `inbox_system` composition root (system 8) and `inbox_blob_fate` |
| `lib/fmt/playbook` | Canonical playbook parser, validator, writer, and SHA-256 hasher |
| `lib/io/qmp` | Non-blocking Unix-socket QMP client port |
| `lib/sim/qmpsim` | Simulated QMP peer behind `qmp_port` |
| `tools/postshadow` | Read-only shadow comparison tool for posting drafts against exports |
| `tools/deskimage` | C tool: `nftables` and `dnsmasq` allow-list generator from canonical playbooks |
| `systems/venue/calendar/catalog` | Calendar content entries (kinds 4121..4127) and `calendar_table` tool row 3 |
| `systems/venue/shared/venue_calendar_content` | 64-slot `venue.calendar_content` shared selector |
| `systems/venue/calendar/calendar_view` | `get_event_content` view handler for `calendar.content_answered` |
