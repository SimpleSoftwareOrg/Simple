# assist.desk_ask

Pure module handling the posting desk's three actions (`desk_claim`, `desk_report`, `desk_renew`) in
`systems/posting` subsystem `assist` (scope 4).
It holds no writable static data, performs no I/O, reads no clock, allocates nothing, and calls no other
system module.
It uses `systems/posting/assist/catalog`, `assist.desk_jobs` (selector and pure helpers), and `posting.content`.

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md),
[docs/posting/desk.md](../../../../docs/posting/desk.md), and
[systems/desk/work/club_calls/README.md](../../../desk/work/club_calls/README.md).

## Declared tools (family `posting`)

Declaration rows live in `systems/posting/assist/catalog/assist_desk_table.c`.

| Index | Tool | Action | Purpose |
|---:|---|---|---|
| 0 | `posting_desk_claim` | `desk_claim` | Claims the oldest due desk job or re-answers the job held by this desk. |
| 1 | `posting_desk_report` | `desk_report` | Reports `live`, `failed`, `unknown`, or `stopped` with `lease_seq` and evidence hashes. |
| 2 | `posting_desk_renew` | `desk_renew` | Extends the lease deadline of the job held by this desk. |
| 12 | `posting_desk_blob` | `desk_blob` | Returns the approved text blob bytes of the leased job held by this desk. |

Tools `3..7` belong to `assist.desk_setup` and tools `8..11` belong to `assist.manual_ask`; `desk_ask` ignores them.

## Caller gating (fail closed)

- Only `CALL_CALLER_READER` (`2`) with `person != 0` listed and enabled by `assist.desk_caller_set` is admitted.
- An empty allow-list refuses everyone.
- `CALL_CALLER_PERSON` (`1`), `CALL_CALLER_LOGGED` (`3`), `person == 0`, and unlisted readers always receive
  `not_allowed` (`is_error = 1`), regardless of what jobs exist.
- Because `editorial.posting_ask` requires `CALL_CALLER_PERSON`, the desk's identity is refused by every other
  action of the `posting` family.

## Wire answers

All replies are compact JSON encoded through `lib/view/rows` (matching `mcpserve.reply`) with no trailing newline
and no unknown or duplicate keys.

- Claim with no due job: `{"status":"none"}`.
- Claim with a job: `{"status":"job","job_id":"...","pub_id":"...","playbook_hash":"...","content_hash":"...",
  "lease_seq":N,"lease_end_utc":T,"site_id":S,"flags":F,"text_hash":"...","text_bytes":B,"images":[]}`.
  Text is sent strictly by reference (`text_hash` = SHA-256 of the canonical 9-field JSON object built from approved
  facts, `text_bytes` = byte length `2..8192`), never inline.
- Report ack (including repeat with matching `job_id`, `lease_seq`, and `worker_id`): `{"status":"ok"}`.
- Renew ack: `{"status":"ok","lease_end_utc":T}`.
- Blob fetch (`desk_blob`, args `job_id`, `lease_seq`, `hash`): returns the exact canonical 9-field JSON object bytes
  that `desk_claim` hashed via `lib/view/rows` (`is_error = 0`, at most `8192` bytes, fitting `ROWS_TEXT_MAX = 32768`).
  Any missing job, other worker's job, wrong `lease_seq`, image job, untypeable or oversized object, or hash mismatch
  returns `"not_found"` (`is_error = 1`), byte-identical to a missing blob. An expired lease emits `assist.lease_expired`
  and returns `"lease_lost"`.
  A job whose post may no longer go out (see below) also returns `"not_found"`.
- Refusals (`is_error = 1`): `not_allowed`, `not_found`, `lease_lost`, `job_unknown`, `invalid_argument`, `bad_content`,
  `unavailable`.

## The check before every answer (`desk_ask_send_refusal`)

`src/desk_ask_check.c` asks the same questions as an API send: is the post approved, not withdrawn, not changed since the
approval, is its event unchanged, not cancelled, not over, public, and is the channel on and in desk mode.

| Call | When the post may not go out |
|---|---|
| `desk_claim` | refuses with `bad_content`; a job that may go out is offered first, so a dead one does not hold the queue |
| `desk_renew` | does not extend the lease and refuses with `bad_content: ` and one reason of the list below |
| `desk_blob` | refuses with `not_found` |
| `desk_report` | keeps the report and answers `ok`; the audit row carries reason `7` (`bad_content`) |

Reasons: `the post is not known here`, `the event was cancelled`, `the event moved`, `the event is over`,
`the event is not public`, `the event is gone`, `the post was withdrawn`, `nobody has approved this post`,
`the post changed after the approval`, `the channel is switched off`, `the post is already closed`.
`systems/desk/shared/club_calls_parse` reads these texts; a text it does not know still stops the desk.
A lost lease is answered first (`lease_lost`), whatever the post's state. After `live` for such a post
`editorial.pub_follow` tells a person.

## Desk field object (`desk_ask_build_content_json`)

`desk_ask_build_content_json` is a single pure function that reads `posting_content_desk_facts` and emits one compact
JSON object with no extra whitespace, fixed key order below, and JSON escapes `\"`, `\\`, `\n`, and `\t`.
Every character across every emitted field must pass `posting_desk_json` (every valid UTF-8 character but controls
other than `\n` and `\t`, `0x7F` and the marks that turn text around), and the encoded object must be at most `8192` bytes. `systems/desk/work/content_bind` accepts any subset of the 9
closed field names as string values, so absent or empty sources are omitted rather than sent as empty strings.

| Order | Field | Source | When absent or empty |
|---:|---|---|---|
| 1 | `title` | `calendar.event_named` (`event->name`) | Omitted |
| 2 | `short_text` | `short_description_bg` (`lang == "bg"`) else `short_description_en` | Omitted |
| 3 | `body_text` | Approved `editorial.post_drafted` text (`post->text`) | Omitted |
| 4 | `event_date` | `event->start_utc` in local time (`YYYY-MM-DD`, via `rule_zone_set` or UTC) | Omitted |
| 5 | `event_time` | `start_utc` (and `end_utc` if later) in local time (`HH:MM` or `HH:MM-HH:MM`) | Omitted |
| 6 | `lineup` | `calendar.event_content_set` `djs` (`\n`-separated) | Omitted |
| 7 | `dress_code` | `dress_code_bg` (`lang == "bg"`) else `dress_code` | Omitted |
| 8 | `ticket_note` | `calendar.event_tickets_set` rows (`<name>: <free or E.CC EUR>[ (per couple)]`, `\n`-joined) | Omitted |
| 9 | `event_url` | No source in `posting.content` or `venue.calendar` | Always omitted |

Approval checks run before building the object: `posting_content_lookup`, `desk_ask_content_approved`, and matching
`posting_content_post_hash` against `job->approval_hash`. `post->text` is bound by `content_hash`, and event fields
(`name`, `start_utc`, `end_utc`, `djs`, teasers, dress code, tickets) are bound by `drafting`'s `source_hash` so edits
after approval mark the post `stale`. Note that `editorial.rule_zone_set` is not included in `source_hash`.
`source_hash` takes every event field a desk plan carries, whatever parts the route's form leaves out of the text
(`draft_form_source_test`, `the_hash_follows_what_a_desk_plan_carries_without_the_form`). The hash of the approval
itself does not: of the calendar it covers only what `posting_approval` names. A term or price in those fields is
judged at approval (`editorial/outgoing_fields`); the claim does not judge it again.

The compact JSON builder itself lives in the shared pure helper `systems/posting/shared/posting_desk_json`
(`posting_desk_json_build`); `desk_ask_build_content_json` adapts `posting_content_desk_facts` to it.
If any emitted character is refused (including invalid UTF-8 bytes), `desk_claim` refuses the job on the same
`desk_ask_content_refusal` -> `desk_ask_refuse_claim` path used for images with
`"bad_content: text not typeable (<N> character[s])"`, counting untypeable items across all emitted fields even past
byte `8192`. If all characters pass and the encoded object exceeds `8192` bytes, `desk_claim` refuses with
`"bad_content: field object exceeds 8192 bytes"`. No `assist.job_claimed` is emitted, and post text is never placed in
a refusal string or audit record. The limit is in bytes: a Cyrillic letter is 2, so an object with only a body holds
4,088 Cyrillic letters. The desk refuses at content binding what its keys cannot type yet, such as line breaks and emoji.
`desk_ask_next_unclaimed` also skips any job whose publication is already in
`waits_person`, while keeping `desk_ask_content_refusal` as the last defence.

## Mismatches with `systems/desk/work/content_bind/README.md`

1. **Transport and HTTP envelope:** `content_bind` sets `to_blob = 1` and expects `POST /mcp` to return HTTP 200
   with the raw blob bytes as the HTTP response body (and raw HTTP `404` / `413` on missing or oversized blobs).
   `apps/club` has only `POST /mcp` served by `mcpserve`, which always returns HTTP 200 with a JSON-RPC 2.0 envelope
   wrapping tool text in `result.content[0].text`. It cannot emit raw binary HTTP bodies or HTTP 404/413 from a tool.
2. **Text blob payload shape (closed):** `desk_claim` now hashes and `desk_blob` now returns the compact 9-field JSON
   object described above, validated to `<= 8192` bytes and the characters above.
3. **Images:** `lib/drv/blobs` accepts arbitrary bytes up to `1048576` bytes (it does not refuse image bytes).
   Images cannot be served here because `docs/posting/content.md` section 3 forbids image bytes in the club's
   event log, state, and blob store, `calendar.event_images_set` stores only `order`, `variant`, and public
   `https://` URLs with no hash or byte size, and `desk_claim` refuses jobs with `image_count > 0`.
4. **Publication visibility on refusal (resolved):** Approval refuses untypeable or oversized desk posts in
   `editorial.posting_ask`, and `editorial.publications` moves a due desk publication that cannot be typed, exceeds
   8,192 bytes, or carries images to `editorial.pub_waits_person` (`reason = EDITORIAL_WAIT_DESK_CONTENT = 5`).
   `desk_ask_content_refusal` stays as the last defence for any job still in `due`, and `desk_ask_next_unclaimed`
   skips jobs already in `waits_person`.

## Field notes and mismatches with `desk_jobs` and `club_calls`

- `site_id` (`1..65535`) and `flags` (`0..3`) are required by `club_calls` but absent from `desk_jobs`.
  `assist.desk_site_set` sets them per channel (`1..16`); when unset, `site_id` defaults to `channel` and
  `flags` defaults to `0`.
- `content_hash` uses `desk_jobs`'s `approval_hash`, verified against `posting_content_post_hash`.
- `images`: `club_calls` requires `{hash, bytes}` blob metadata per image, while `calendar.event_images_set`
  (and `posting.content`) stores only `order`, `variant`, and public `https://` URLs with no SHA-256 hash or
  byte size. Jobs with `image_count == 0` emit `"images":[]`; jobs with `image_count > 0` are refused with
  `bad_content: image hash and byte size are not recorded in calendar.event_images_set` rather than inventing
  fake hashes or dropping images. The v2 approval hash preimage covers `variant` and `url` only, not image bytes.
- `lease_renewed`: `desk_jobs` has no renew event; `assist.lease_renewed` is tracked in `assist.desk_ask`, and
  `desk_ask` expires overdue leases on `assist.clock.tick` using the renewed `lease_end_utc`.
- Lease expiry follows `docs/posting/records.md` section 3, `docs/posting/desk.md` section 9, `desk_jobs`, and
  `publications`: `assist.lease_expired` closes the job and moves the publication to `pub_unknown` (`reason = 5`),
  refusing the old lease with `lease_lost`. It is not made claimable again (to prevent double posting).

## Audit

Every completed call writes one `assist.desk_audited` event (32 B): `job_id` (or zero), `call_conn`, `person`,
`action` (`0..3`), `caller` (`0..3`), `outcome` (`1..4`), and `reason` (`0..15`). No content, URL, or reason text
is written to the audit record.
Every completed `desk_blob` call writes one `assist.desk_blob_audited` event (32 B) with the same shape (`action = 0`)
and no content.

## Tests

`tests/desk_ask_bench.c` runs the module under `evtest` with invented values and the jobs and content stubs.
`desk_ask_access_test`, `desk_ask_actions_test`, `desk_ask_wire_test`, `desk_ask_blob_test` and
`desk_ask_content_json_test` cover access, actions, wire answers, blobs and the field object.
`desk_ask_audit_report_ids_test`, `desk_ask_audit_report_body_test`,
`desk_ask_audit_report_fields_test`, `desk_ask_audit_report_state_test`,
`desk_ask_audit_renew_args_test` and `desk_ask_audit_renew_state_test` pin report and renew refusals.
`desk_ask_audit_blob_args_test` and `desk_ask_audit_claim_state_test` pin blob argument and claim content refusals.
`desk_ask_send_check_test` changes the post, the event or the channel after the claim and asks each action.
`desk_ask_audit_envelope_test` pins ticket, address, reader, scratch and clock refusals.
`desk_ask_audit_settings_test`, `desk_ask_audit_lease_test`, `desk_ask_audit_reported_test`,
`desk_ask_audit_audited_test` and `desk_ask_audit_shape_test` pin stored-event fold refusals and accepted inputs.
`desk_ask_audit_content_test` pins field-object argument refusals.
`desk_ask_fuzz` sends structured and raw arguments and stored events through the module.

## Limits and failure cases

- Callers allow-list: `16`; active leases: `64`; closed history ring: `4,096`; audit ring: `64`.
- Lease minutes: default `15`, bounded `1..120` via `assist.desk_lease_minutes_set`.
- Evidence hashes per report: `0..8` (32 bytes each, lowercase hex); URL: `0..512` printable ASCII (live only).
- `reason` in `desk_report` is validated as a string of at most `64` bytes and not stored.
- `pub_id` in `desk_report` may be all zero (matching `club_calls`'s `bad job` report); if non-zero it must match
  the claimed job's `pub_id`.
- State size: `desk_ask_state` is `135,984` bytes (`<= EV_MAX_STATE_BYTES`).
