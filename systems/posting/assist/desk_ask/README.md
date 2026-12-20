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
  Text is sent strictly by reference (`text_hash` = SHA-256 of approved text bytes in `posting.content`,
  `text_bytes` = byte length `0..8192`), never inline.
- Report ack (including repeat with matching `job_id`, `lease_seq`, and `worker_id`): `{"status":"ok"}`.
- Renew ack: `{"status":"ok","lease_end_utc":T}`.
- Refusals (`is_error = 1`): `not_allowed`, `lease_lost`, `job_unknown`, `invalid_argument`, `bad_content`,
  `unavailable`.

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

## Limits and failure cases

- Callers allow-list: `16`; active leases: `64`; closed history ring: `4,096`; audit ring: `64`.
- Lease minutes: default `15`, bounded `1..120` via `assist.desk_lease_minutes_set`.
- Evidence hashes per report: `0..8` (32 bytes each, lowercase hex); URL: `0..512` printable ASCII (live only).
- `reason` in `desk_report` is validated as a string of at most `64` bytes and not stored.
- `pub_id` in `desk_report` may be all zero (matching `club_calls`'s `bad job` report); if non-zero it must match
  the claimed job's `pub_id`.
- State size: `desk_ask_state` is `135,984` bytes (`<= EV_MAX_STATE_BYTES`).
