# Inbox open decisions: what each option costs to build
*Owner note. It describes the tree as it stands and decides nothing. Design source: `docs/posting/reading.md`.*
Daemon column: yes when an option changes a package `clubd` already links or needs a new driver/binding in `lib/drv/root`
or `apps/club`. `apps/club` does not link `systems/inbox` yet (`systems/inbox/README.md`, `docs/posting/operate.md`).
## 1. Per-text removable blobs
### What is built today
- `systems/inbox/README.md`: `mail.messages` removes `text_hash`/`sender_hash`/`text_bytes` at the deadline (30 days open, 7
  closed default), emits `mail.message_removed` and keeps the hash in a 1,024-entry ring; `inbox_blob_fate` gives 0 unknown,
  1 present, 2 removed when no live record holds it (`systems/inbox/mail/messages/README.md`); approved reply text has its
  own 90-day sweep and fate (`systems/inbox/mail/replies/README.md`).
- Gap: a message text has no own blob; a driver must slice each `sources.text_span` range and store it under `text_hash`
  in a removable store (`systems/inbox/README.md`; `systems/inbox/sources/telegram_in/README.md`).
- `systems/inbox/sources/telegram_in/README.md`: one HTTP answer is one blob (`to_blob = 1`); `sources.text_span` carries
  `blob_hash`, `offset`, `raw_bytes`, `text_hash`, `text_bytes`; `text_hash` is over decoded UTF-8 text.
- `systems/inbox/sources/reviews_in/README.md`: same answer shape; `text_hash` is over the decoded comment.
- `systems/inbox/sources/hooks_in/README.md`: body is one raw blob; `text_span`/`text_hash` are over raw escaped JSON bytes;
  `docs/posting/reading.md` §9a says that raw body blob stays until a removal driver exists.
- `lib/drv/blobs/README.md`: `BLOBS_BYTES_MAX` 1,048,576 bytes per blob, removes no blob (ruling R), about 1,055,500 bytes
  static plus windows `2 x 1,048,576 + 8`; disk is blob bytes, staging up to 8 x 1 MiB plus temp; `lib/drv/media/README.md`
  has fate-checked removal and stepped reaping (`media_reap_step`), a 1 MiB work window and a 1 MiB read window per slot.
### Options
Both need a new slicer driver/package fed by `sources.text_span` (`systems/inbox/README.md`; `telegram_in/README.md`): it reads
the answer blob, applies each source's hash rule (decoded UTF-8 for `telegram_in`/`reviews_in`, raw escaped bytes for
`hooks_in`), stores under `text_hash`, reports stored/failed through a new `sources` catalog event, and adds the slicer,
`systems/inbox/sources/catalog` entry/lock, `systems/inbox/system` instance/input/budgets
(`systems/inbox/system/README.md`), and app wiring; `inbox_blob_fate` is already exported.
#### Option (a): add deletion to `lib/drv/blobs`.
- Changes `lib/drv/blobs` (remove/reap API and fate check), tests, crash tests, fuzz; changes `lib/drv/root` and `apps/club/app`
  for the sweep binding. Daemon `clubd`: yes. Static memory stays the blobs size; disk adds text blobs (same bytes as answer
  blobs unless those remain). Breaks ruling R: permanent and expiring files share a directory, so deletion must prove no
  stored record names the hash (`lib/drv/blobs/README.md`).
- Test: simulated filesystem fixtures prove fate 1 until the last reference expires, fate 2 removes the file, shared text
  survives until both expire, a crash at every sweep step loses no live blob, and the raw log holds no text bytes
  (`docs/posting/reading.md` §8).
#### Option (b): separate swept store modeled on `lib/drv/media`.
- New driver package (for example `lib/drv/swept_blobs`) with hash store, fate check, stepped reap, crash tests, fuzz; changes
  `lib/drv/root`, `apps/club/app`, `apps/club/clubd` to own its separate store/directory and pass `inbox_blob_fate`. Daemon
  `clubd`: yes. Static memory follows media: about 1 MiB work window and 1 MiB read window per streaming slot
  (`lib/drv/media/README.md`); no README gives a total. Disk is each text blob's bytes; the raw answer blob stays in
  `lib/drv/blobs` unless the ingest edge also keeps it out of permanent storage.
- Test: the deadline, sharing, crash-restart, and raw-log checks of (a), plus proving no permanent blob under the blobs
  directory is touched and the separate directory sweeps its staging files at start, as `lib/drv/media` does.
#### Recommendation: "(b), to keep permanent and expiring files strictly apart."
## 2. The ingest worker's caller class
### What is built today
- `lib/mod/call/catalog/call_catalog.h`: `CALL_CALLER_PERSON` (1), `CALL_CALLER_READER` (2), `CALL_CALLER_LOGGED` (3).
  `call_catalog.c` bounds the ticket field to 1..3; 48 lock files under `systems/` and `lib/` pin that range and 31
  catalog sources bound it to 1..3. `lib/mod/mcpserve/src/mcpserve_admit.c` sets the class from `caller_admit`: service
  identity 2, signed-in email 1, log mode 3; `mcpserve_send.c` and `lib/mod/call/src/call_on.c` reject classes outside 1..3;
  `lib/mod/mcpserve/catalog/README.md`: `mcpserve.pending` stores only a `reader` bit 0..1, rebuilt by `mcpserve_resume.c`.
- `systems/house/shared/house_access/src/house_access_caller.c` admits only class 1;
  `systems/inbox/mail/inbox_ask/README.md`, `inbox_setup/README.md`, and `mail_link/README.md` require class 1 for people.
- `systems/inbox/sources/submit_ask/README.md`: requires class 2, `person != 0`, and
  `SHA-256("inbox:worker:" || u32_le(person))` in a 4-entry allow-list; it handles only `inbox_submit` and `inbox_known`.
  `systems/posting/assist/desk_ask/README.md` also admits readers, with its own caller allow-list.
### Options
#### Option (a): reuse `CALL_CALLER_READER`.
- No code or package change: use the existing reader service identity and add the worker person to the submit allow-list
  through `inbox_caller_add` (`systems/inbox/sources/sources_setup/README.md`); no static memory or disk change. Risk: class 2
  is also the posting desk worker's class (`desk_ask`); isolation rests on each module's allow-list (`submit_ask`, `desk_ask`),
  not on the class. Daemon `clubd`: no.
- Test: a listed reader submits and answers `known`; unlisted reader, person, and logged caller get the same refusal; the
  same reader calling inbox read, setup, or link tools is refused; a reader not in the desk list is refused by desk tools.
  Existing `submit_ask_auth_test` and `inbox_ask_access_test` cover much of this.
#### Option (b): add a dedicated ingest-only class or narrow tool rule.
- Dedicated class: add a fourth class in `call_catalog.h`, widen the bound in `call_catalog.c` and 31 catalog sources,
  regenerate 48 lock files, update `call_on.c`, `mcpserve_send.c`, `mcpserve_admit.c`, `mcpserve_resume.c`. Parking needs
  wider than the 0..1 `reader` bit in `mcpserve.pending` (`lib/mod/mcpserve/catalog/README.md`), a new catalog entry/version;
  `lib/view/caller/README.md` has only one service identity (identity 2), so a new credential rule is needed. Widening an
  existing range is a readers-first deploy (`docs/architecture.md` §6.4). Size: large; daemon yes (`call` and `mcpserve` are
  linked in `clubd`).
- Narrow tool rule: keep class 2 and range 1..3; add an allow-list in `lib/mod/mcpserve` (or a distinct server
  identity/rule) so the ingest service may call only the two submit tools and read nothing. `mcpserve` state is 263,128 bytes
  and scratch 1,699,584 bytes (`lib/mod/mcpserve/README.md`), no new number given. No 48-lock change, but a field added to the
  endpoint server row changes its layout and needs a new catalog entry and two deploys (`docs/architecture.md` §6.4). Size:
  medium; daemon yes for the `mcpserve` change.
- Test: a new class or rule accepts `inbox_submit`/`inbox_known` only; every read, setup, link, erase, and audit tool refuses
  before parsing arguments; parking/resuming preserves the class; desk service is unchanged; submit allow-list and refusal
  texts stay byte-identical.
#### Recommendation: "(b)."
## 3. Erasing everything of one sender
### What is built today
- `systems/inbox/mail/inbox_setup/README.md`: owner tool 16 `inbox_erase_thread` takes a `thread_id` and confirmation, emits
  `mail.thread_erased` once and up to 64 `mail.message_removed` facts (reason 2) per call, reports `remaining` for follow-up
  calls, and turns blob fate to 2 once no live message shares a hash. It says `erase_sender` is not built: reading defines
  no cross-channel sender tool, sources hash sender marks differently, and `mail.messages` zeroes `sender_hash` on removal.
- `systems/inbox/mail/messages/README.md`, `messages.h`: each slot holds `sender_hash`, but selectors cover messages, threads,
  removal queue, blob fate, window, and person; none looks up by sender. No raw sender mark enters an event, state, or selector.
- `systems/inbox/sources/telegram_in/src/telegram_in_hash.c`: sender hash is `SHA-256("tg:from:<from_id>")` or
  `SHA-256("tg:channel:<chat_id>")`; `reviews_in/src/reviews_in_hash.c`: domain-prefixed `SHA-256` of the review name;
  `systems/inbox/sources/hooks_in/src/hooks_in_hash.c`: the `hook:acct:` domain;
  `systems/inbox/sources/submit_ask/README.md`: an opaque 64-hex worker digest, hash rule
  unknown to the module.
- `docs/posting/reading.md` §3 keeps no cross-channel identity graph and requires explicit thread/person linking; §9 "Erasure
  contact" leaves the operator: published contact and steps to verify the sender mark, run owner erasure, honour backup
  rotation, confirm done. Tool arguments sit in `call.request_8` and `call.asked`
  (`systems/inbox/sources/submit_ask/README.md`), so a raw sender mark as an argument would persist in the log.
- Existing thread erasure sweeps only each message's `text_hash` (`inbox_setup/src/inbox_setup_actions.c`); recipient id blobs
  live separately under hashes in `lib/drv/blobs` (`systems/inbox/README.md`).
### Options
`docs/posting/reading.md` writes no option list for sender erasure. The tree supports two:
#### Option (a): erasure thread by thread with the built `inbox_erase_thread`.
- No package changes; no static memory or disk change. Requires the operator to find every thread id of that sender and
  repeat until `remaining` is 0. Daemon `clubd`: no. Limits: one sender mark gives different hashes per channel, `submit_ask`
  takes an opaque digest, and there is no cross-channel index; this cannot prove every thread of one sender on all channels
  was erased. Existing `inbox_setup_actions_test`/`inbox_setup_test` prove tombstone, 66-message batching, fate 2, zero leak.
#### Option (b): add a sender-level erase tool (`erase_sender`).
- New owner action in `systems/inbox/mail/inbox_setup` (arguments, confirmation, audit, up to 64 removals per call as thread
  erase), a sender lookup/removal path in `systems/inbox/mail/messages`, and any tombstone/audit change in
  `systems/inbox/mail/inbox_view`; `systems/inbox/mail/catalog` gains the tool row and any new action range, and its lock
  grows. `mail.messages` must remove only that sender's messages in a mixed-sender thread and leave others visible; a thread
  with no messages left becomes expired/hidden. A raw sender mark cannot be a tool argument (it would sit in `call.request_8`),
  so the tool takes per-channel sender hashes or a digest; a per-source hash helper is needed if the operator starts from the
  raw mark. Removing recipient blobs needs the question 1 store and a record of their hashes, which message slots do not hold
  today. No README gives a new static size; existing `mail_messages_book` is 223,456 bytes and `mail.inbox_audit` 229,416
  bytes (`systems/inbox/mail/messages/README.md`, `inbox_view/README.md`); budgets are in `systems/inbox/system/README.md`.
  Daemon `clubd`: no for the inbox packages; a required swept store is question 1's change.
- Test: owner-only erasure with confirmation removes and hides every message for one channel's sender hash across threads;
  a mixed-sender thread keeps the other sender's messages; batching reports `remaining`; fate turns 2; shared blobs survive;
  the raw log holds no sender mark or text; a missing, expired, or unpermitted target gives no existence oracle; a sender
  mark on another channel is not matched; with a swept store, recipient blobs disappear too.
#### Recommendation: none written.
## 4. A model that drafts replies
### What is built today
- `systems/inbox/mail/replies/README.md`: state supports `author_kind` model (2) and person (1). A model draft sets
  `disclosure = 1`, `model_drafted = 1`, `disclosure_version = 1`; edits and rewrites preserve them (a rewrite records a
  person author while keeping the flags); approval, ready, and `mail_actor` check `disclosure == model_drafted` and a non-zero
  version when model-drafted. Old logs derive flag and version from `disclosure`.
- `systems/inbox/mail/inbox_ask/README.md` and `systems/inbox/mail/catalog/mail_inbox_table.c`: tool 5
  `inbox_reply_draft_model` only records a supplied text blob hash with model authorship and disclosure set; no model runs
  (`docs/posting/operate.md`: no automated model runs).
- Events carry only `disclosure` 0..1 (`systems/inbox/mail/catalog/README.md`); `mail.reply_approved` does not carry
  `model_drafted` or `disclosure_version` (`docs/posting/reading.md` gaps), though state and view expose them
  (`systems/inbox/mail/inbox_view/README.md` prints `disclosure_version`).
- `systems/inbox/mail/mail_actor/README.md` passes `disclosure` and checks the flag; senders build bodies from recipient and
  text blobs only (`systems/inbox/sources/telegram_send/src/telegram_send_request.c`, `reviews_send_request.c`,
  `hooks_send_request.c`), so no disclosure wording is attached or length-checked. Wording config, `disclosure_version` per
  channel/locale, deterministic attachment, and actor length refusal (`docs/posting/reading.md` §7) are not built.
- `systems/inbox/README.md` "Not yet built": drafting text with a model and the reader/summarising model; message entries omit
  `summary` and `label` (`docs/posting/reading.md` gaps; `systems/inbox/mail/catalog/README.md`).
- `docs/posting/verifier-options.md`: the desk places a vision model at a hosted HTTPS service through `lib/drv/https` and
  `lib/mod/outcall`, or on loopback through the same path; `lib/io/httpsx` always uses TLS on port 443, so local needs TLS on
  443 or a planned loopback port/transport option. `docs/posting/reading.md` §8 puts inbox model placement at local, external
  API, or disabled. Both files use the same two placements and `outcall`/HTTPS path, but neither names a service or says one
  service serves both; inbox needs text drafting/summary while the desk needs closed frame answers, so one service could serve
  both only if it offers both capabilities (not stated in these files).
### Options
For (a) and (b), a new pure drafting-client package in `systems/inbox/mail` is needed: it turns an allowed thread's text blob
reference into `outcall.want`/`outcall.request_blobs`, validates the answer against the closed schema of
`docs/posting/reading.md` §4
(closed `label` enum, bounded plain UTF-8 `summary`/`draft`, no extra keys), writes a draft only as unapproved data, and adds
`mail` catalog entries, lock rows, and an `inbox_system` instance/budgets. §4 forbids tools on the model, routing from content,
automatic replies, and non-plain display. Both also need the §7 disclosure configuration, deterministic line attachment, and
actor refusal when a channel limit would cut the line; today only the flag is stored (`systems/inbox/mail/replies/README.md`,
`systems/inbox/mail/catalog/README.md`). No README gives a new module size; existing `mail_replies_book` is 254,312 bytes and
budgets are in `systems/inbox/system/README.md`.
#### Option (a): local model only.
- Needs the client and disclosure work above, plus `lib/io/httpsx` loopback port/transport (or TLS on port 443 with a trusted
  certificate), local model settings, and wiring; changes `lib/io/httpsx`, `systems/inbox/mail/*`, `systems/inbox/system`,
  `apps/club`/`clubd`. Daemon `clubd`: yes (`httpsx` is linked through `lib/drv/root`). Static code memory adds the new module
  state (no README number); model software/weights are workstation disk, not code memory (several GB is an estimate in
  `docs/posting/verifier-options.md`).
- Test: simulated host with a scripted loopback twin accepts only valid closed-schema answers, rejects malformed, extra-key,
  out-of-set, overlong, and control-character output, emits no state transition and no automatic send, adds the configured
  disclosure line exactly once, refuses approval/send when a length limit would cut it, keeps text out of the raw log, and
  replays identically; a loopback port/TLS test pins the new transport option.
#### Option (b): external API model under signed DPA and zero-retention terms.
- Needs the client and disclosure work above; reuses `lib/drv/https`, `lib/mod/outcall`, and blob-part encoding, adds a model
  secret binding and settings row in `apps/club` (HTTPS driver 3,003,464 bytes and `httpsx` 834,576 bytes,
  `lib/drv/https/README.md`, `lib/io/httpsx/README.md`), and sends text off-host, needing operator duties in
  `docs/posting/reading.md` §9. Daemon `clubd`: yes for the new secret binding/settings and inbox wiring. Static memory adds
  the new module state (no README number); disk is the existing blob store.
- Test: simulated host with a scripted HTTPS twin proves the request carries only the allowed thread's text blob reference and
  no secret enters events or logs; only valid closed-schema answers create a draft; timeout, refusal, malformed, or bad-schema
  answers cause no transition and no send; disclosure attachment and actor length refusal work; the same input replays to
  identical state; raw-log scan finds no text.
#### Option (c): models disabled by default.
- No client package: keep the built hash-only `inbox_reply_draft_model` path and state disclosure checks, optionally a setting
  that keeps model drafting off; no new static memory or disk. Daemon `clubd`: no for the guard; existing
  `inbox_ask_replies_test`/`replies_policy_test` pin the flag and version rules.
- Test: with models disabled no outbound model call is emitted and only pre-uploaded model drafts reach the existing state
  checks; the raw log contains no text; replay is identical.
#### Recommendation: "(c) until DPIA and provider terms are signed; prefer (a)."
## Cost summary

| Question | Options | Code size (reason) | Daemon change |
|---|---|---|---|
| 1. Per-text blobs | a: delete in blobs; b: separate swept store | a medium (blobs + slicer); b large (media-like store + slicer) | yes |
| 2. Caller class | a: reuse reader; b: dedicated class or narrow rule | a small (config); b class large (48 locks, 31 catalogs); b rule medium | a no; b yes |
| 3. Erase sender | a: per-thread tool; b: add sender tool | a small (no code); b medium (setup, messages, view, catalog, blobs) | a no; b no |
| 4. Model drafting | a: local; b: external; c: disabled | a large (client, disclosure, loopback); b medium (client, binding); c small | a yes; b yes; c no |
## Questions for the owner
1. Expiring blob store: `a` (deletion in `lib/drv/blobs`) or `b` (separate swept store)?
2. Ingest worker identity: `a` (reuse reader) or `b` (new class or narrow rule)?
3. If question 2 is `b`: `class` or `rule`?
4. Erasing one sender: `a` (per-thread tool only) or `b` (add a sender-level tool)?
5. Model placement: `a` (local), `b` (external API), or `c` (disabled)?
6. If question 5 is `a` or `b`: use the same model placement for inbox and desk, `yes` or `no`?
7. Disclosure wording source if a model is enabled: `startup` config or owner `event`?
