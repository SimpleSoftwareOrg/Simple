# assist.desk_jobs

Pure module for desk job management in `systems/posting` subsystem `assist` (scope 4).
It holds no writable static data, does no I/O, reads no clock, allocates nothing, and calls no other system module.
It uses `systems/posting/assist/catalog`, `systems/posting/editorial/catalog`, and `lib/fmt/sha256`.

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md),
[docs/posting/desk.md](../../../../docs/posting/desk.md), and
[docs/posting/playbooks.md](../../../../docs/posting/playbooks.md).

## Public interface

| Function | Purpose |
|---|---|
| `desk_jobs_init` | Clears caller-owned `desk_jobs_state`, sets lease to 15 minutes and identity unset (`0`). |
| `desk_jobs_set_identity` | Sets the single authorized desk worker identity (`1..UINT32_MAX`). |
| `desk_jobs_set_lease_minutes` | Sets lease length in minutes (`1..120`, default `15`). |
| `desk_jobs_pub_key` | Computes `SHA-256(post_id || revision_le32 || channel)[0..16]`. |
| `desk_jobs_job_key` | Computes `SHA-256("desk-job" || pub_id)[0..16]`. |
| `desk_jobs_set_playbook` | Emits `assist.playbook_set` for one channel (`1..16`, name `[a-z][a-z0-9_]*`, max 32 B). |
| `desk_jobs_open` | Opens one job for a due desk publication (`mode == 3`), idempotent by `pub_id`. |
| `desk_jobs_due` | Lists open unclaimed jobs oldest first for the configured desk identity. |
| `desk_jobs_claim` | Claims one job exclusively, emitting `assist.job_claimed` and `editorial.pub_in_flight`. |
| `desk_jobs_tick` | Expires claimed leases at or past `lease_end_utc`, emitting `assist.lease_expired` and `editorial.pub_unknown`. |
| `desk_jobs_report` | Accepts a report from the lease holder before expiry and emits the matching publication fact. |
| `desk_jobs_fold` | Folds one stored `assist.*` event with full bounds and transition checks. |
| `desk_jobs_open_count` | Returns the count of currently open jobs (`0..64`). |
| `desk_jobs_open_list` | Lists all open jobs oldest first. |
| `desk_jobs_claim_of` | Returns the active claim view of a claimed job. |
| `desk_jobs_for_channel` | Lists open jobs for one channel (`1..16`) oldest first. |
| `desk_jobs_evidence_of` | Returns stored evidence hashes and outcome metadata for one `pub_id`. |
| `desk_jobs_playbook_of` | Returns the configured playbook name and hash for one channel. |

`desk_jobs_module` exposes the `assist.desk_jobs` selector (`ev_module`) folding `assist.*`, `editorial.pub_due` (via slot 0),
`assist.clock.tick`, and `assist.clock.wake`. The `editorial.pub_due` handler queues pending due events (`pending_due[64]`) and
emits `assist.clock.wake`; `assist.clock.tick` drains one queued event per tick using `posting.content` to read the approved hash.
The claim view carries only `job_id`, `pub_id`, `post_id`, `revision`, `approval_hash`, `playbook_hash`,
`playbook_name`, `channel`, `lease_seq`, `lease_end_utc`, and `text_selector` (`"posts_text_of"`).
No credential, token, or secret field exists in any request, view, state, or event.

## Rules and state transitions

- Identity: `desk_identity == 0` refuses every `due`, `claim`, and `report` request with `ASSIST_REJECTED_UNAUTHORIZED`.
- Lease: default 15 minutes, bounded 1 to 120 minutes. A report requires `now_utc < lease_end_utc`. A tick expires
  a claimed job when `now_utc >= lease_end_utc`.
- Expiry: an expired job moves to closed history (`DESK_JOB_EXPIRED`) and emits `editorial.pub_unknown` with reason
  `EDITORIAL_UNKNOWN_LEASE_EXPIRED` (`5`). Its `pub_id` is never reopened as due.
- Reports: mapped to `editorial.pub_live` (`actor = 3`, `confirmed` 1 only with an evidence hash), `editorial.pub_failed` (`actor = 3`,
  `retryable = submitted == 0`), or `editorial.pub_unknown` (`reason = 2`). A `stopped` report never comes from the
  worker as a publication state: `desk_jobs` emits `editorial.pub_failed` (`actor = 1`, `retryable = 1`) when
  `submitted == 0`, or `editorial.pub_waits_person` (mapped stop reason) when `submitted == 1`.
- Cross-subsystem border: `tools/evborders.py` forbids `assist/desk_jobs` from linking `editorial/posts` or
  `editorial/publications`. `desk_jobs` uses only `editorial/catalog`, computes `pub_id` via `lib/fmt/sha256` with the
  same formula as `publications_key`, and names `posts_text_of` in `desk_job_claim_view.text_selector`.

## Limits and failure cases

- Open jobs cap: `64` (`ASSIST_REJECTED_FULL`); the publication stays due.
- Evidence history cap: `4,096` closed jobs/publications; oldest entry evicted when full.
- Evidence hashes per report: `0..8` SHA-256 digests (`32` bytes each); no raw evidence bytes are stored.
- Live URL tail: `0..512` bytes, printable ASCII without control characters, only allowed when `result == live`.
- State size: `desk_jobs_state` is `1,261,808` bytes (`<= EV_MAX_STATE_BYTES`).
- `desk_jobs_fold` validates every stored field, reserved byte, tail length sum, and state transition; invalid
  records are ignored and increment `unapplied` (saturating at `UINT32_MAX`).

## Tests and fuzz target

- `desk_jobs_claim_test`: identity, exclusive claim, lease bounds and expiry, and due ordering.
- `desk_jobs_report_test`: report mapping, evidence storage, and field refusals.
- `desk_jobs_capacity_test`: open cap, idempotency, mode and playbook refusals, and pending due drain.
- `desk_jobs_select_test`: limits, selectors, and playbook name validation.
- `desk_jobs_arg_refusal_test`: key, identity, lease, playbook name, and reason text refusals.
- `desk_jobs_request_refusal_test`: open, claim, due, tick, and selector refusals.
- `desk_jobs_report_refusal_test`: report lease and field refusals, bad URLs, and the refused high URL byte.
- `desk_jobs_fold_refusal_test`: fold length, playbook, opened, rejected, and pending due refusals.
- `desk_jobs_fold_event_refusal_test`: stored claimed, expired, and reported event refusals.
- `desk_jobs_module_refusal_test`: pub_due handler mode refusal and tick rejection codes.
- `desk_jobs_fuzz`: arbitrary stored events, requests, and selectors never break state invariants.
