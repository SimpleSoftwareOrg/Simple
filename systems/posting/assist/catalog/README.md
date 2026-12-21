# posting.assist catalog

The catalog of the `assist` subsystem of `systems/posting` (proposed system 7, scope 4, kinds from 16384).
It lists the `clock`, `call`, `declare`, and `io` library catalogs.
All 18 own entries are external and consumed. No credential, token, or secret field exists in any entry.

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md),
[docs/posting/channels.md](../../../../docs/posting/channels.md),
[docs/posting/desk.md](../../../../docs/posting/desk.md), and
[docs/posting/playbooks.md](../../../../docs/posting/playbooks.md).

## Entries

| Index | Kind | Entry | Fixed (B) | Tail (max B) | Head + max (B) |
|---:|---:|---|---:|---:|---:|
| 0 | 16384 | `assist.job_opened` | 160 | none | 192 |
| 1 | 16385 | `assist.job_claimed` | 40 | none | 72 |
| 2 | 16386 | `assist.lease_expired` | 56 | none | 88 |
| 3 | 16387 | `assist.job_reported` | 56 | text 768 | 856 |
| 4 | 16388 | `assist.rejected` | 24 | none | 56 |
| 5 | 16389 | `assist.playbook_set` | 40 | text 32 | 104 |
| 6 | 16390 | `assist.manual_opened` | 80 | none | 112 |
| 7 | 16391 | `assist.manual_link_recorded` | 32 | text 512 | 576 |
| 8 | 16392 | `assist.manual_closed` | 32 | none | 64 |
| 9 | 16393 | `assist.manual_alerted` | 32 | none | 64 |
| 10 | 16394 | `clock.tick` | library | - | - |
| 11 | 16395 | `clock.wake` | library | - | - |
| 12 | 16396 | `call.asked` | library | - | - |
| 13 | 16397 | `call.reply` | library | - | - |
| 14 | 16398 | `declare.row` | library | - | - |
| 15 | 16399 | `assist.desk_caller_set` | 8 | none | 40 |
| 16 | 16400 | `assist.desk_site_set` | 8 | none | 40 |
| 17 | 16401 | `assist.desk_lease_minutes_set` | 8 | none | 40 |
| 18 | 16402 | `assist.lease_renewed` | 40 | none | 72 |
| 19 | 16403 | `assist.desk_audited` | 32 | none | 64 |
| 20 | 16404 | `assist.setup_audited` | 56 | none | 88 |
| 21 | 16405 | `io.blob_part` | library | - | - |
| 22 | 16406 | `io.blob_close` | library | - | - |
| 23 | 16407 | `io.blob_stored` | library | - | - |
| 24 | 16408 | `assist.manual_audited` | 32 | none | 64 |
| 25 | 16409 | `assist.desk_blob_audited` | 32 | none | 64 |

## Layouts and tails

- `assist.job_opened` carries `job_id`, `pub_id`, `post_id`, `due_utc`, `revision`, `attempt`, `channel`,
  `playbook_name_bytes`, `approval_hash`, `playbook_hash`, and zero-padded `playbook_name[32]`.
- `assist.job_claimed` carries `job_id`, `lease_seq` (`1..INT64_MAX`), `lease_end_utc`, and `worker_id` (`1..UINT32_MAX`).
- `assist.lease_expired` carries `job_id`, `pub_id`, `lease_seq`, `expired_utc`, `worker_id`, and `channel`.
- `assist.job_reported` carries result (`1` live, `2` failed, `3` unknown, `4` stopped), `stop_reason` (`0` none,
  `1..11` matching `playbooks.md`), `submitted` (`0..1`), and `evidence_count` (`0..8`). Its tail holds
  `evidence_bytes` (`0..256`, `evidence_count * 32` bytes of SHA-256 digests) followed by `url_bytes` (`0..512`,
  live address when `result` is live).
- `assist.rejected` carries `subject[16]` and `reason` (`1..12`), shaped like `editorial.rejected`.
- `assist.playbook_set` carries `playbook_hash[32]`, `channel` (`1..16`), `name_bytes` (`1..32`), and the playbook
  name in its text tail.
- `assist.manual_opened` carries `pub_id`, `post_id`, `due_utc`, `revision`, `attempt`, `channel`, and
  `approval_hash`.
- `assist.manual_link_recorded` carries `pub_id`, `recorded_utc`, `person` (`1..UINT32_MAX`), `url_bytes` (`1..512`),
  `channel` (`1..16`), and the recorded `https://` address in its text tail.
- `assist.manual_closed` carries `pub_id`, `closed_utc`, `person` (`1..UINT32_MAX`), `channel` (`1..16`), and
  `reason` (`1` cancelled, `2` skipped, `3` wrong channel, `4` duplicate, `5` other).
- `assist.manual_alerted` carries `pub_id`, `due_utc`, `revision` (`1..UINT32_MAX`), and `channel` (`1..16`).
- `assist.desk_caller_set` carries `person` (`1..UINT32_MAX`) and `enabled` (`0..1`).
- `assist.desk_site_set` carries `site_id` (`1..65535`), `channel` (`1..16`), and `flags` (`0..3`).
- `assist.desk_lease_minutes_set` carries `lease_minutes` (`1..120`).
- `assist.lease_renewed` carries `job_id`, `lease_seq` (`1..INT64_MAX`), `lease_end_utc`, and `worker_id` (`1..UINT32_MAX`).
- `assist.desk_audited` carries `job_id` (or zero), `call_conn`, `person`, `action` (`0..3`), `caller` (`0..3`),
  `outcome` (`1..4`), and `reason` (`0..15`), with no content.
- `assist.setup_audited` carries `value_hash[32]`, `call_conn`, `person`, `action`, `caller`, `setting_kind`,
  `outcome` (`1..4`), and `reason` (`0..63`), with no secret or raw credential.
- `assist.manual_audited` carries `pub_id` (or zero), `call_conn`, `person`, `action` (`0..4`), `caller` (`0..3`),
  `outcome` (`1..4`), and `reason` (`0..15`), with no text or URL.
- `assist.desk_blob_audited` carries `job_id` (or zero), `call_conn`, `person`, `action` (`0`), `caller` (`0..3`),
  `outcome` (`1..4`), and `reason` (`0..15`), with no content.
- `assist_desk_table.c` declares `posting_desk_claim`, `posting_desk_report`, and `posting_desk_renew` under family
  `posting` (`desk_claim`, `desk_report`, `desk_renew`).

## Limits and failure cases

- Every struct is fixed-width, naturally aligned, and zero-padded with explicit `reserved` bytes.
- Every `evcat_values` call checks declared scalar bounds, tail length sums, and zero reserved bytes.
- `lease_seq` is bounded to `1..INT64_MAX` because `ev_field` stores bounds as `int64_t`.
- `worker_id` is `uint32_t` (`1..UINT32_MAX`), matching `editorial` person ids; `0` means unset.
- `assist.lock` is generated by `python3 -I -B tools/evlock.py write systems/posting/assist/catalog`.
- No allocation, no macros beyond include guards, no comments, and no dependencies outside `lib/rt/evdecl`,
  `lib/view/declare`, and the `clock`, `call`, `declare`, and `io` library catalogs.
