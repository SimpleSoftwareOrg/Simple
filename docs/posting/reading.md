# Reading inbound messages: data classes, retention, and the reader/actor split

*Status: design note (issue 360). `systems/inbox` is merged (system 8); no `apps/club` wiring or MCP tool yet.*

Simple's posting system handles outbound **posts** and **publications** approved by a person.
A later step reads inbound guest text (direct messages, comments, and reviews) into one list so a person can answer.
Inbound text is untrusted input and personal data. For a venue, it can reveal sensitive facts about a person.

This note defines data classes, records, minimisation, the reader/actor split, allowed sources, access rules,
disclosure lines, the retention sweep, operator duties, and open questions.

## How this fits Simple's architecture

- **Permanent events:** every event in the raw event file is append-only and never deleted (`docs/architecture.md` §9).
  Catalogs are append-only and hash-chained (§6.2).
- **Removable blobs:** payloads that must expire cannot live in events. Today `lib/drv/blobs` keeps blobs forever
  (ruling R). By contrast, `lib/drv/media` supports fate-checked removal (`cases_media_fate`: 0 unknown, 1 used,
  2 only erased) and stepped reaping (`media_reap_step`). Inbound message bodies need that removable store shape.
- **Per-person encryption:** `docs/architecture.md` §9.5 plans key-per-person encryption for personal data, not built yet.
- **Restricted records precedent:** `systems/house` uses `house_access` (roles, grants, no existence oracle),
  `cases.audit` (metadata-only audit events, split windows, refusal caps), and `apps/club/reads` (CI read regression).
- **Secrets:** credentials never enter events (`docs/architecture.md` §9.6). They are stripped on entry and injected
  by the driver on exit.
- **Placement:** inbound messages live in a later system of their own (for example, `systems/inbox`). No subsystem
  slot of `systems/posting` is reserved for them.

## 1. Data classes and retention

| Data class | Sensitivity | Where stored | Retention | Notes |
| --- | --- | --- | --- | --- |
| Message body | Untrusted, sensitive | Swept blob | 30 d open; 7 d closed | Event holds SHA-256 and length. |
| Raw sender mark | Personal data | Swept blob | Same as body | Never in events or audit. |
| Channel thread id | Pseudonymous id | Swept blob | 30 d open; 7 d closed | For active replies and grouping. |
| Model summary (text) | Derived, untrusted | Swept blob | Max 30 d (<= body) | Swept with its body. |
| Model label (enum) | Closed set enum | Event field | Aggregate count | Cleared on sweep; no free text. |
| Unapproved draft | May echo guest text | Swept blob | 7 d max; drop on close | Unsaved typing never stored. |
| Approved reply | May echo guest facts | Swept blob (text) | 90 d | Event keeps hash, flags, version. |
| Dedup key | Internal check | Selector digest | 90 d (rotating key) | Keyed SHA-256; no raw text. |
| Audit row | Access metadata | Event field | Permanent | No body, mark, thread id, or text. |

**Never stored:**
- API tokens, webhook secrets, session cookies, and sign-in credentials (`docs/architecture.md` §9.6).
- Raw HTTP headers, webhook envelopes, and e-mail routing headers beyond the extracted message fields.
- Unrequested channel profile data (avatars, bios, follower counts, friend lists, phone numbers outside text).
- Attachments or media bytes not explicitly accepted into a separate swept media store.
- Model chain-of-thought, raw prompts, and transient edits to a draft before saving.
- Automatic joins to `venue.people`, `reservations`, or `house.cases`.

Note: because `lib/drv/blobs` does not remove blobs yet, the swept blobs above require a dedicated removable store
modeled on `lib/drv/media` (see Open Question 1).

## 2. Records and states in outline

### Records

| Record | Fields (outline) |
| --- | --- |
| `thread` | Random `thread_id`, `channel`, `channel_thread_hash` + len, `person_id` (0 = unlinked), first/last `time_us`, `state`, `expires_at_s`. |
| `message` | Random `message_id`, `thread_id`, `channel`, source, `time_us`, `dedup_digest`, body/sender/summary hash + len, `label`, `state`. |
| `reply` | Random `reply_id`, `thread_id`, `message_id`, `person_id`, `model_drafted`, `disclosure_version`, draft/approved hash + len, approvals, `state`. |

Random internal ids follow `cases_keep`'s pattern so ids never leak sequence counts or external identifiers.
All times come from the host event header (`time_us`) so replay produces identical states and deadlines.

### States and who may cause each

| State | Meaning | Caused by | Allowed from |
| --- | --- | --- | --- |
| `new` | Inbound message arrived and is unread | Ingest adapter or MCP worker submit | (created) |
| `seen` | An authorised person opened or read it | Active owner (or granted responder) | `new` |
| `answered` | Approved reply sent and confirmed by actor | Actor result event after owner approval and recipient confirm | `new`, `seen` |
| `dropped` | No reply needed (e.g. spam or closed elsewhere) | Active owner (or granted responder) | `new`, `seen` |
| `removed` | Retention deadline reached or owner erased it | Clock sweep module, or owner erasure tool | `new`, `seen`, `answered`, `dropped` |

- A failed send leaves the message `seen` (not `answered`) so a person can decide whether to retry.
- `removed` is terminal. Neither an external source nor a model may resurrect, drop, or answer a message.
- A model never causes any state transition. It only proposes a summary, label, or draft blob.

## 3. Minimisation and explicit person linking

### Minimisation rules

1. Extract only four inbound fields at the edge: message text, channel enum, arrival time, and channel-side sender mark
   (plus the channel thread id needed to answer).
2. Drop all other metadata at the edge before emitting any event or writing any blob.
3. Bound every field in bytes and validate UTF-8 and control characters before storage or display.
4. Keep no cross-channel identity graph. Two threads from the same handle on two channels stay separate.

### Explicit link to a person record

No message or thread is ever joined to `venue.people`, `reservations`, or `house.cases` automatically.
Name, handle, e-mail, phone, and model guesses never create a link.

Linking requires an explicit owner action (dedicated tool, e.g. `link_thread_person`) carrying:
- The internal `thread_id` and target active `person_id` in `venue.people`.
- A short `reason` (bounded text, no guest quote).
- A `confirm` string matching `link thread <id> to person <id>` (modeled on `erase_case_data` in `cases.ask`).

The link writes a metadata event (`thread.linked`) and sets `person_id` in the thread selector.
It copies no fields from `venue.people` into posting blobs, and no message text into `venue.people`.
Unlinking clears `person_id` in the selector. Erasing a thread clears the link and sweeps its blobs at once.

## 4. Reader and actor split

Three capabilities are tracked: seeing **untrusted text**, holding a **credential or session**, and being able to **send**
(act on an outside channel).

**Hard rule:** no component and no single run holds all three capabilities together.

| Component | Untrusted text | Credential / session | Can send | Role |
| --- | --- | --- | --- | --- |
| Ingest worker / webhook edge | Yes | Yes (read-only / verify) | No | Verifies source, strips headers/secrets, writes `new` message |
| Event log core & pure posting modules | No (hashes only) | No | No | Validates, orders, folds state, emits intent events |
| Reader (parser or summarising model) | Yes | No | No | Produces closed-schema label and bounded summary as data |
| Drafting model (optional helper) | Yes | No | No | Produces draft reply text as unapproved data |
| Person (owner / responder UI) | Yes (plain text) | Yes (own sign-in) | No | Reads, edits, approves text, confirms recipient |
| Actor (HTTPS send driver + secrets) | No | Yes (send token) | Yes | Sends approved reply text to confirmed recipient only |
| Retention sweep driver | No (hashes, fate) | No | No | Deletes blobs whose fate is expired or erased |

The person's signed-in session cannot send directly to any channel. It can only emit an approval event after checking
the exact text and confirming the recipient. The actor runs later in a separate step, reads only the approved reply blob
and recipient, fetches its credential from `lib/drv/secrets`, and never sees inbound message bodies or model summaries.

### Keeping instruction-like text from steering anything

1. **No tools on readers:** the reader and drafting model have zero tools that send, link, dismiss, erase, or fetch.
2. **Data-only output:** model output must pass `validate()` against a closed enum (`label`) and bounded plain UTF-8
   (`summary`, `draft`). Free-form JSON actions and extra keys are rejected.
3. **No routing from content:** destination channel, thread id, recipient handle, person link, and disclosure settings
   come only from stored metadata and the person's confirmation, never from message text or model output.
4. **Plain-text display:** UI views render inbound text and model output strictly as plain text. No HTML, scripts,
   auto-loaded remote images, or executable markdown.
5. **No automatic replies or chaining:** reader output never triggers an actor call. A human approval event sits between them.
6. **Strict bounds:** oversized or malformed inputs are rejected before folding or display, using the same defensive
   style as `lib/drv/media`.

## 5. Allowed sources and duplicate detection

Only official APIs and site notification e-mail are allowed. Driven browsers, headless scrapers, personal session cookies,
and private reverse-engineered endpoints are forbidden.

| Source | Arrival | Duplicate key | Notes |
| --- | --- | --- | --- |
| Messaging bot API | Poll (cursor) or signed webhook | `(channel, bot_update_id)` and message id | Read-only bot token; verify HMAC. |
| Business profile reviews API | Poll (scheduled HTTPS GET) | `(channel, review_id, revision_time)` | Edits arrive as new revisions. |
| Social page API (comments, DMs) | Signed webhook; optional poll | `(channel, channel_message_id)` or `comment_id` | Drop raw payload at edge. |
| Notification e-mail | Worker submit over MCP | `(channel, site_message_id)` or `Message-ID` hash | Strip headers and attachments. |

Duplicate rules:
- The dedup selector stores a keyed SHA-256 digest of `(channel, external_id)` using a rotating key (90-day window).
- A duplicate inside the window is an idempotent no-op. It does not create a second message or resurrect a `removed` one.
- If a notification e-mail lacks a site message id, the worker computes the digest from the `Message-ID` header before
  dropping all headers.

**MCP caller note:** today `lib/mod/mcpserve` defines `CALL_CALLER_PERSON` (1), `CALL_CALLER_READER` (2), and
`CALL_CALLER_LOGGED` (3). `house_access` refuses classes 2 and 3. The e-mail worker must use a narrow ingest-only caller
identity that can only submit `new` messages and can read nothing (see Open Question 5).

## 6. Access roles and read audit

Default policy matches `systems/house/shared/house_access`: fail closed, and no existence oracle.

| Caller | Allowed actions | Refused actions |
| --- | --- | --- |
| Owner (active `person`, owner) | Read, `seen`/`dismissed`, draft, approve, confirm, link/unlink, audit, erase | None in posting scope |
| Granted responder (staff + grant) | Off by default: read granted, `seen`/`dismissed`, draft | Approve, link, audit, erase |
| Staff without grant | None | Everything (answers "not found") |
| Service reader (class 2) and log mode (class 3) | None | Everything (refused) |
| Ingest worker (ingest-only credential) | Submit `new` message | Every read, state change, link, erase, and audit |
| Removed or inactive person | None | Everything (refused immediately via `house_roles` tombstone) |

**No existence oracle:** missing, expired, erased, and unpermitted threads return the exact same "not found" answer.
Only the owner's audit view distinguishes `2 refused` from `3 not found`.

### What a read leaves in the log

Following `cases.viewed` and `cases.audit`, every read and action writes one metadata-only audit event in the same step
as its reply:
- Caller `person_id`, connection/caller class, action (`list`, `get`, `draft`, `approve`, `dismiss`, `link`, `erase`, `audit`).
- Internal `thread_id` (0 for lists), count of rows shown, outcome (`1 allowed`, `2 refused`, `3 not found`, `4 invalid`).
- Host header `time_us`.
- **Never** included: message body, sender mark, channel thread id, model summary, or reply text.

Refusals use a separate rolling display window from allowed calls, with a per-person per-day cap (64 individual rows,
then one folded count row), so failed probes cannot evict allowed audit entries.

CI regression follows `apps/club/reads`: an invented log with active, expired, erased, and unpermitted threads queried by
every role, pinning zero existence oracle and zero leaked text of expired or erased items.

## 7. Disclosure line for model-drafted replies

Where law or operator policy requires disclosure, a reply drafted with a model carries a disclosure line.

- **Wording is configuration:** stored in operator config (per channel and locale), never hard-coded in C modules or this
  public repository. Each configured text has a numeric `disclosure_version` and an `enabled` flag.
- **Where it is set:** loaded at host startup from the operator's read-only config (or set by an owner-only config event
  carrying no secrets). Modules read the active setting and never invent or rewrite wording.
- **When it is added:** attached deterministically when a draft is created with `model_drafted = true` and policy enables
  disclosure for that channel. The person sees the exact line in the preview before approving.
- **At send time:** the actor checks that `model_drafted` agrees with the disclosure flag and refuses to send if the
  channel's length limit would cut or drop the disclosure line.
- **In the log:** the approval event stores `model_drafted` (bool) and `disclosure_version` (integer), not the wording.

## 8. Retention sweep

### What it removes and when

| Target | Trigger |
| --- | --- |
| Message body, raw sender mark, channel thread id, model summary | 30 days after arrival, or 7 days after `answered`/`dropped` (earlier wins) |
| Unapproved drafted reply | 7 days after creation, or immediately on approve, dismiss, or expire |
| Approved reply text blob | 90 days after send (unless shortened by operator config) |
| All blobs of a thread | Immediately when an owner executes an erasure request |

### How it runs

- Pure posting modules compare each record's `expires_at_s` against the clock tick's time (`lib/drv/clock`, asked clock)
  and emit `removed` events. Replay sees the same ticks and head times, so state is deterministic.
- The sweep driver runs on schedule (e.g. hourly or nightly), immediately after an owner erasure event, and at startup
  to finish any interrupted pass.
- It uses a fate callback modeled on `cases_media_fate`: `0` unknown, `1` used by any live record, `2` referenced only
  by expired or erased records. A blob is removed only for fate `2`, so shared content stays while any live copy needs it.
- Removals are crash-safe and stepped (like `media_reap_step`). Events stay intact with dangling hashes and `expired` state.
- Swept blob directories stay separate from permanent backups, or backups rotate out within the operator's erasure window.

### How its work is proven

A deterministic test runs on `lib/sim/hostsim`, `lib/sim/simclock`, and `lib/sim/simfs` (like `club_media_test` and
`cases_gate_fate_test`) with invented fixtures:
1. Seed messages: open past 30 days, `answered` past 7 days, `dropped` past 7 days, active 1-day-old, an unapproved
   draft past 7 days, an approved reply at 89 and 90 days, and two messages sharing identical body bytes.
2. Advance `simclock` to 1 second before each deadline: blobs remain readable and fate is `1`.
3. Advance to the deadline: `clock.tick` fires, state becomes `expired`, fate becomes `2`, sweep deletes the blob, and
   reads return absent. The shared blob survives until both messages expire.
4. Trigger an owner erasure: target blobs disappear immediately before the deadline.
5. Inject `SIMFS_FAULT_DIE` at every sweep step: restart finishes cleanly with no torn file and no live blob deleted.
6. Scan the raw event log: zero plaintext bytes of any body, sender mark, channel thread id, or reply text appear.
7. Replay the log: identical `removed` states byte for byte.

## 9. Operator duties outside the code

Before enabling inbound reading in any deployment, the operator must have four items in place:

| Item | What the operator must record |
| --- | --- |
| DPIA | Risks of sensitive guest text, APIs, and models; mitigations (minimisation, retention, split, no auto-replies, access caps). |
| Lawful basis | Basis for reading, replying, short storage, model use, explicit person linking, and 90-day reply retention. |
| Provider terms | Written check per channel: API rules, webhooks, caching, deletion duties, and external model prohibitions. |
| Erasure contact | Published contact and steps: verify sender mark, run owner erasure, honour backup rotation, confirm done. |

## 10. Open questions and recommendations

1. **Store for expiring blobs.** Options: (a) add deletion to `lib/drv/blobs` (breaks ruling R); (b) separate swept store
   modeled on `lib/drv/media`. **Recommendation:** (b), to keep permanent and expiring files strictly apart.
2. **Channel thread id storage.** Options: (a) plain event field (breaks short retention); (b) removable blob; (c) encrypted
   event field once §9.5 key store exists. **Recommendation:** (b) now; revisit (c) after §9.5 ships.
3. **Approved reply text.** Options: (a) permanent event field (risks storing echoed guest facts forever); (b) 90-day blob
   with metadata in events. **Recommendation:** (b).
4. **Staff read/reply access.** Options: (a) owners only at first; (b) owners plus time-bounded `cases`-style grants.
   **Recommendation:** (a) for the first release; add grants only if volume demands it.
5. **Ingest worker caller class.** Options: (a) reuse `CALL_CALLER_READER`; (b) add a dedicated ingest-only class or
   narrow tool rule that can only submit `new` messages and read nothing. **Recommendation:** (b).
6. **Exact retention durations.** Options: (a) 30d open / 7d closed / 7d draft / 90d approved; (b) shorter 14d / 3d / 3d /
   30d; (c) operator-configured ceilings. **Recommendation:** (a) as defaults with (c) to shorten, never indefinite.
7. **Editing a model draft and disclosure.** Options: (a) keep disclosure whenever a model drafted the starting text;
   (b) allow clearing after a full rewrite and confirmation. **Recommendation:** (a) unless the person starts from blank.
8. **Model placement.** Options: (a) local model only; (b) external API model under signed DPA and zero-retention terms;
   (c) models disabled by default. **Recommendation:** (c) until DPIA and provider terms are signed; prefer (a).
9. **Post-expiry duplicate suppression.** Options: (a) API cursor only (may resurrect on replay); (b) 90-day keyed digest
   tombstone with rotating key. **Recommendation:** (b).
10. **Audit log retention.** Options: (a) indefinite metadata-only events (matches §9 and `cases.audit`); (b) rolling file
    outside the event log. **Recommendation:** (a), with no message text, sender mark, or thread id ever logged.

## Built so far and open gaps

- §1: no per-text removable blob slicer driver exists; `sources.text_span` points into the full answer blob (`systems/inbox/sources`).
- §2: `mail.thread_opened`, `mail.message_received`, and `mail.reply_drafted` omit `person_id`, `summary`, `label`,
  `expires_at_s`, and `message_id` (`systems/inbox/mail/catalog`).
- §2: answer windows (`mail.set_answer_window`) are per-channel (`0..31536000` s, default `0`), not per-record
  (`systems/inbox/mail/catalog`, `systems/inbox/mail/replies`).
- §3: explicit person linking (`link_thread_person`, `thread.linked`) is not built (`systems/inbox/mail`).
- §4: reader and drafting models, outbound reply sender, and `apps/club` wiring are not built (`systems/inbox`).
- §5: social page API, notification e-mail ingest, and an ingest-only MCP caller class are not built (`systems/inbox/sources`, `lib/mod/mcpserve`).
- §6: `house_access` role checks, metadata-only read audit, and `apps/club/reads` regression are not built (`systems/inbox/mail/messages`).
- §7: `mail.reply_approved` stores `disclosure` (`0..1`), not `model_drafted` or `disclosure_version` (`systems/inbox/mail/catalog`).
- §8: `sources` `outcall.queue` fan-out raises `inbox.system` `step_bytes` to 2,097,152 B (`systems/inbox/system`).
