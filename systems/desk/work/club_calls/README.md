# desk work club_calls module

Pure event-sourced client for the club's MCP endpoint in `systems/desk/work`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
All HTTP calls go through `lib/mod/outcall` (`outcall.want` -> `outcall.go` -> `outcall.request_headers` ->
driver -> `outcall.answered_headers` -> `outcall.result` -> `outcall.done`).

## Protocol contract

The module calls MCP tool `posting` over `POST <path>` (default `/mcp`) with `Content-Type: application/json`.
Authorization uses a `lib/fmt/cred` template `GROUP(LITERAL("Bearer "), SECRET(<secret_name>))` (default name
`DESK_CLUB_TOKEN`). Secret bytes never enter any event or module state.
Every JSON-RPC 2.0 `tools/call` body carries `_meta` with protocol version `2026-07-28` and empty client capabilities.
Each request also sends three literal extra headers beside the bearer authorization template:
`MCP-Protocol-Version: 2026-07-28`, `Mcp-Method: tools/call`, and `Mcp-Name: posting`.
The three header values are literals and never secrets.
Old logs with `outcall.answered` fold to the same state.

| Operation | Code | Action | `to_blob` | Request arguments |
|---|---|---|---|---|
| claim | 1 | `desk_claim` | 1 | `action` |
| report | 2 | `desk_report` | 0 | `action`, `job_id`, `pub_id`, `lease_seq`, `result`, `reason`, `stop_reason`, `submitted`, `url`, `evidence_hashes` |
| renew | 3 | `desk_renew` | 0 | `action`, `job_id`, `lease_seq` |

- `desk_claim` sets `to_blob = 1` so large answers and inline text are delivered via the blob store and never written
  inline into the event log. When a job carries a text reference (`text_hash` plus `text_bytes > 0`, even without
  optional `text_blob_hash`) or any image reference, `club_calls` emits `work.club_job_content` (`committed = 0` on
  answer to record the inferred blob hash, then `committed = 1` on `outcall.done`) so
  `systems/desk/work/content_bind` fetches and verifies the blobs before `work.run_wanted` is emitted. Inline text
  with no image reference does not fetch blobs.
- `work.club_fail_detail` carries content fetch/typeability/staging failure codes (and `untypeable_count` for
  `"text not typeable"`); `club_calls` formats the exact `"reason"` in `desk_report` when `work.content_failed` arrives.
- `desk_report` repeats with the same `lease_seq` until acknowledged; the club uses `lease_seq` to treat repeats as
  idempotent.
- `desk_renew` is included because `desk_jobs` leases expire. Setting `lease_renew_s = 0` disables periodic renew.

## Response shapes (strict)

Outer envelope: JSON-RPC `2.0` object with either `result` (`content` array whose first item has `type: "text"` and
string `text`, plus optional `isError`) or `error` (`message`, `code`). Duplicate `jsonrpc`, `isError`, `type`, or
`text` keys fail parsing.

Inner JSON inside `content[0].text`:

- `desk_claim` no job: `{"status":"none"}` (no extra keys).
- `desk_claim` job: `{"status":"job", ...}` with every required key and no unknown or duplicate keys:
  - `job_id` (32 hex, non-zero), `pub_id` (32 hex, non-zero)
  - `playbook_hash` (64 hex), `content_hash` (64 hex)
  - `lease_seq` (1..`INT64_MAX`), `lease_end_utc` (> 0)
  - `site_id` (1..65535), `flags` (0..3)
  - `images` (0..4 objects with strictly `hash` 64 hex and `bytes` 1..16777216)
  - text by reference (`text_hash` 64 hex + `text_bytes` 0..8192 + optional `text_blob_hash` 64 hex;
    when `text_blob_hash` is absent, `text_hash` is used as the fetched blob hash if `text_bytes > 0`)
    OR inline `text` (string <= 8192 B, hashed with SHA-256; raw bytes never enter any entry)
- `desk_report` ack: `{"status":"ok"}`.
- `desk_renew` ack: `{"status":"ok","lease_end_utc":<positive integer>}`.
- Refusals (status JSON, `isError: true`, or JSON-RPC error): `lease_lost`, `job_unknown`, `not_allowed`.

Any claim job answer that parses with a missing, out-of-range, duplicate, mixed text, or unknown field is rejected
as `bad job`. It is never started. If `job_id` and `lease_seq` were valid and unduplicated, a `failed` report with
`reason: "bad job"` and zeroed `pub_id` is queued.
An answer the parser refuses, for example inline `text` longer than 8,192 B, is a bad answer, not a bad job:
it is never started and no report is queued.

## Flow, gating, and recovery

- **Claim gating:** claims only on `clock.tick` when configured, idle, console unlocked, no run active, no call in
  flight, no pending report, and UTC working hours allow.
- **No free text to input:** only hashes and approved refs enter `work.run_wanted`.
- **Site refusal:** `work.site_start_refused` queues a `stopped` report with the mapped refusal reason (waits
  person, resting, outside hours, too soon, other active) so the club does not immediately re-offer the job.
  A disabled site (`WORK_START_DISABLED`, 6) has no club reason detail and reports `precond` with detail 0.
- **Run end mapping:**
  - `DRY_RUN` + `DONE` -> `stopped` (`dry run`).
  - `DONE` + confirmed `readback_live` -> `live` (`submitted: true`, URL and evidence hashes).
  - `UNKNOWN` or any run at/after submit (`gate_opened`, `readback_started`, or `readback_live`) without confirmed live
    read-back -> `unknown` (`submitted: true`), never `failed`.
  - Pre-submit `DONE` (for example `PREPARE_ONLY`) or other stop -> `stopped` with mapped reason.
  - `WORK_STOP_VERIFIER_REFUSED` (10) maps to `WORK_CLUB_STOP_MODEL_BAD_REPLY` (10) and reports
    `reason = "model_bad_reply"`. The club shows a refusal as a bad reply until it gets its own code;
    `systems/posting/assist/desk_ask` validates the reason text but does not keep it.
  - `WORK_STOP_CONTROL_MISSING` (11) maps to `WORK_CLUB_STOP_CONTROL` (6) and reports `reason = "control"`.
- **Report retries:** lost or transient failures repeat with the same `lease_seq` using bounded exponential backoff
  (default 5 s base, 300 s max; honors `Retry-After` up to 3600 s).
- **Refusals:** `lease_lost`, `job_unknown`, `not_allowed`, or HTTP 401/403 drop a pending report with
  `work.club_report_done` and increment `reports_dropped` (and `leases_lost` where applicable).
  During an active run, a refused `desk_renew` emits `work.run_stop_wanted` to stop the run before its next step.
- **Post may not go out:** a `desk_renew` refused with `bad_content` records `work.club_claim_done` outcome 7 with the reason in
  `detail` and emits `work.run_stop_wanted` reason 4. The lease is not lost: the run's end is still reported. Before the
  submit click the run stops and the report is `stopped`; after it the read-back finishes and the report carries the link.
- **Failed reports** send `stop_reason` 0: the club accepts a stop reason only with `stopped`.
- **Restart:** `EV_KIND_STARTED` marks the console locked (fail closed), clears in-flight calls and staged jobs,
  and resumes any pending report immediately on the next tick without claiming a second job.
- **Wake discipline:** `outcall.want` is emitted only in `clock.tick`, never in `outcall.done`, preventing wiring cycles.

## Limits

- Host: 1..253 bytes; path: 1..64 bytes (default `/mcp`); secret name: 1..64 bytes (default `DESK_CLUB_TOKEN`).
- Budget: default 10,000 ms, max 15,000 ms.
- Lease renew interval: 0..7,200 s (0 disables).
- Backoff base: default 5 s (max 600 s); backoff max: default 300 s (max 3,600 s).
- Inline text: max 8,192 B; images: max 4 (1..16,777,216 B each); evidence hashes: max 8; URL: max 512 B.

## Tests

`tests/club_calls_req_test.c`, `tests/club_calls_parse_test.c`, `tests/club_calls_flow_test.c`,
`tests/club_calls_secret_test.c`, the refusal audit tests `tests/club_calls_audit_*_test.c`,
and fuzz target `tests/club_calls_fuzz.c`.
