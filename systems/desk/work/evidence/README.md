# desk work evidence module

Pure event-sourced module that indexes what every desk run left behind and decides which frame blobs must be removed.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- **Index per run:** folds `work.playbook_loaded`, `work.step_classes_set`, `work.retention_set`, `work.run_started`,
  `work.step_started`, `work.step_ended`, `work.verify_asked`, `work.verify_answered`, `work.verify_replied`,
  `work.verify_usage`, `work.readback_started`, `work.readback_ended`, `work.run_ended`, `work.frame_removed`,
  `work.tick`, and `guest.screen_frame`.
  Frames arriving between `work.readback_started` and `work.readback_ended` are indexed under that read-back
  run even after `work.run_ended`, and eviction skips the active read-back run.
- **Run record:** keeps playbook hash and version (assigned monotonically per distinct loaded hash starting at 1),
  approval hash (`work.run_started.content_hash`), first and last event sequence numbers (the events themselves are
  the input log), captured frames, and verifier exchanges with token totals.
- **Retention classes:** `WORK_RETENTION_KEEP` (1) and `WORK_RETENTION_SHORT` (2).
  `work.step_classes_set` sets the class of each step for a playbook hash because `work_step` has no class field.
  When no `work.step_classes_set` applies, steps marked `WORK_STEP_FLAG_LANDMARK` or `WORK_QID_SESSION_ALIVE` and
  frames with `guest.screen_frame.short_lived != 0` default to `short`; all other steps default to `keep`.
- **Sweep:** on `work.tick` (time comes from `head->time_us`), every unremoved frame strictly older than its class
  span emits `work.frame_removed` carrying `run_id`, `step_index`, `frame_hash` (the blob hash to delete),
  `retention_class`, and `removed_time_us`. At most 64 removals are emitted per tick.
- **After removal:** the frame record keeps its step, capture time, class, hash, and removal timestamp so readers can
  tell removed frames from hashes that never existed.
- **Replay and restart:** folding the stored log again restores the exact same index with removed frames reported as
  removed, never as an error; a subsequent tick emits nothing for frames already marked removed.

## Limits

| Item | Limit |
|---|---|
| Runs in state | 256 (`EVIDENCE_MAX_RUNS`) |
| Frames in state | 4,096 (`EVIDENCE_MAX_FRAMES`) |
| Verifier exchanges in state | 4,096 (`EVIDENCE_MAX_EXCHANGES`) |
| Playbooks tracked | 64 (`EVIDENCE_MAX_PLAYBOOKS`) |
| Removals per tick | 64 (`EVIDENCE_MAX_SWEEP_PER_TICK`) |
| Short span default / bounds | 86,400 s (24 h) / 3,600..2,592,000 s (1 h..30 d) |
| Keep span default / bounds | 7,776,000 s (90 d) / 604,800..63,072,000 s (7 d..730 d) |

## Eviction and failure cases

- Past 256 runs or 4,096 frames (or 4,096 exchanges), the oldest inactive run whose `short` frames are all removed is
  evicted first along with its frames and exchanges.
- If no run is evictable (every inactive run still has an unremoved `short` frame), new entries are dropped rather than
  evicting live short-lived frame records.
- Invalid `work.retention_set` values (out of bounds or `short_span_s > keep_span_s`) are ignored.
- Duplicate `work.frame_removed` events keep the first removal timestamp.
- A frame whose hash is still present in another unremoved frame record reports `EVIDENCE_FATE_PRESENT`.

## Selectors

`evidence_get_run`, `evidence_list_run` (returns how many entries the run has, also when fewer fit), `evidence_newest_frame`,
`evidence_hash_fate`, `evidence_run_tokens`, `evidence_run_count`,
`evidence_frame_count`, `evidence_exchange_count`, `evidence_short_span_s`, `evidence_keep_span_s`.
`evidence_pack_step_classes` packs a `work.step_classes_set` payload into caller memory.

## Tests

- `tests/evidence_list_in_order_test.c`: ordered frames and verifier exchanges, token totals, versions.
- `tests/evidence_classes_test.c`: per-step classes and default classes.
- `tests/evidence_sweep_test.c`: span boundaries, per-tick limit, retention bounds.
- `tests/evidence_replay_test.c`: restart and replay after sweeps.
- `tests/evidence_capacity_test.c`: run and frame eviction, refusal to evict live short frames.
- `tests/evidence_newest_frame_test.c`: newest frame of a run by order, not by place; other runs and refusals.
- `tests/evidence_fate_test.c`: present, removed and unknown hashes, shared hashes.
- `tests/evidence_limits_test.c`: pinned limits, defaults and bounds.
- `tests/evidence_audit_pack_test.c`: pack and selector argument refusals.
- `tests/evidence_audit_input_test.c`: playbook and class input refusals and playbook capacity.
- `tests/evidence_audit_limits_test.c`: run, frame and exchange capacity limits and eviction.
- `tests/evidence_audit_sweep_test.c`: removal limits, retention changes, clock, duplicates and removals.
- `tests/evidence_audit_frames_test.c`: phases, unknown frame runs, readback and duplicate hashes.
- `tests/evidence_audit_retention_test.c`: retention bounds and refusals.
- `tests/evidence_audit_exchanges_test.c`: unknown run and step refusals, landmark guards, readback and step edges.
- `tests/evidence_fuzz.c`: arbitrary event shapes, extreme and full states, selectors and pack.
