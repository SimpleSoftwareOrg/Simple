# evhandback: check whether the old program can go on with what the new one wrote

`evhandback` runs a new program and an old program in turn on a copy of a `rawfile` event file through `ports_kfs_t`.
It allocates no memory, uses no writable static data, and depends only on `lib/base/core`, `lib/base/ports`,
`lib/rt/evdecl`, `lib/rt/evhost`, and `lib/rt/rawfile` (not `lib/fmt`).

## How it works

1. `evhandback_check` validates the configuration, program tables (`open`, `push`, `run`, `look`, `close`), and file
   callbacks (source `read_all`, `read_at`; work `read_all`, `read_at`, `replace`, `append_sync`), making sure the
   source and work files are not the same file and neither is the other's `.poisoned` sidecar on the same
   `ports_kfs_t` context.
2. It scans the source file read-only with `rawfile_open` (which requires `buffer_bytes` to be at least both
   `EVHANDBACK_MIN_BUFFER_BYTES` and `file.group_max + RAWFILE_COMMIT_BYTES`):
   - counts `RAWFILE_EVENT` and `RAWFILE_RECEIVED` records into `report.source_records`;
   - checks every `rt.step_refused` record (`head.kind == EV_KIND_STEP_REFUSED`); if `payload` is NULL or `head.len`
     is not `sizeof(ev_step_refused)` (32 bytes), it stops the scan, sets `malformed_refusal = true` and
     `file_result = RAWFILE_CORRUPT`, records the first noted refusal place if none was recorded yet, and returns
     `EVHANDBACK_IO`;
   - if a refusal's `reason` is `0` or above `old_program->max_reason`, it records the first noted place (`system`,
     `seq`, `offset`) and counts every unknown reason (up to `EVHANDBACK_MAX_UNKNOWN_REASONS`, 16 distinct rows; extra
     distinct reasons set `more_unknown_reasons` and still count in `unknown_refusals`). Malformed `rt.step_refused`
     records, non-`RAWFILE_OK` results from `rawfile_open` (`EVHANDBACK_ARG` on `RAWFILE_ARG`, otherwise
     `EVHANDBACK_IO`), and `poisoned` files (`EVHANDBACK_IO` with `file_result = RAWFILE_POISONED`) all take
     precedence over `unknown_refusals > 0` (leaving any unknown refusals already scanned and the first noted place
     in `report`). Only when the scan finishes cleanly (`RAWFILE_OK`, not poisoned, no malformed `rt.step_refused`)
     and `unknown_refusals > 0` does it return `EVHANDBACK_CANNOT_READ` without touching the work file or starting
     either program.
3. If the source has fewer records than `min_source_records`, or `input_count` is `0`, or `input_count` is below
   `min_inputs`, it returns `EVHANDBACK_NOT_PROVEN` without starting either program.
4. It copies the source file to the work file in chunks sized by `buffer_bytes` using `read_at`, `replace`, and
   `append_sync`.
5. It opens the work file with `new_program->open` using `EVHOST_SKIP_NONE`, drains `new_program->run` until
   `EVHOST_IDLE`, then pushes each input in `inputs` and drains again after each one (at most
   `EVHANDBACK_MAX_RUN_CALLS`, 1024 groups per drain; runs with 0 steps are searches in the file and have a bound of their own,
   1024 and `evhost_search_runs` of the size of the work file). When the drain after a push ends without one step (`ran->steps`
   was 0 in every call), the input was not run: the verdict is `EVHANDBACK_NOT_PROVEN` with
   `host_result = EVHOST_IDLE` and `input_index`. It then asks each
   question in `questions` with `new_program->look` (storing replies in caller-owned `saved_answers`), and calls
   `new_program->close`.
6. It scans the work file read-only the same way as step 2 into `report.work_records`. If the work file is poisoned,
   corrupt, or holds an unknown refusal reason (`0` or above `old_program->max_reason`), it returns without calling
   `old_program->open`.
7. It opens the work file with `old_program->open` using `EVHOST_SKIP_LISTED` and the caller's `skip_kinds` list,
   relying on the callback to reject unlisted kinds.
   - If `old_program->open` returns `skipped_kind_count > 0` with `skipped_kinds == NULL`, it records `host_result`,
     calls `old_program->close` if `result == EVHOST_OK`, and returns `EVHANDBACK_IO` without copying the skipped
     summary (`skipped` and `skipped_kind_count` stay `0`).
   - Otherwise it copies the skipped summary (`skipped`, up to `EVHOST_MAX_SKIPPED_KINDS` (16) rows of
     `skipped_kinds` verbatim without deduplicating `(system, kind)` pairs, `skipped_kind_count`,
     `more_skipped_kinds`, `future_systems`, `ahead_catalogs`, `system`, `seq`, `offset`) into `report`. Counts above
     `EVHOST_MAX_SKIPPED_KINDS` are clamped to 16 and force `report.more_skipped_kinds` to `true` even when the
     callback left it `false`, while `report.skipped` keeps the returned total.
   - `EVHOST_UNREAD` returns `EVHANDBACK_CANNOT_READ` (unless `skipped_kind_count > 0` with `skipped_kinds == NULL`,
     which returns `EVHANDBACK_IO` with `host_result = EVHOST_UNREAD`).
   - Any other non-`EVHOST_OK` result returns `EVHANDBACK_CANNOT_OPEN` with `host_result` (unless
     `skipped_kind_count > 0` with `skipped_kinds == NULL`, which returns `EVHANDBACK_IO` with `host_result`).
8. It drains `old_program->run`, also when `again_count` is 0, and sends the last `again_count` inputs of `inputs`
   again to `old_program` by the rules of step 5 (an input that was not run is `EVHANDBACK_NOT_PROVEN` here too). It
   then asks each question with `old_program->look`, compares `value`, `bytes`, and `data` byte for byte against the
   answers recorded from `new_program`, and calls `old_program->close`.
   - Any differing answer returns `EVHANDBACK_DIFFERENT` with `question`, `new_value`, `old_value`, `new_bytes`, and
     `old_bytes`.
   - When every check passes, it returns `EVHANDBACK_CAN_GO_BACK` with `report.skipped` holding the total skipped
     count and up to `EVHOST_MAX_SKIPPED_KINDS` (16) rows copied verbatim from `old_program->open`'s `skipped_kinds`
     into `report.skipped_kinds` without deduplicating `(system, kind)` pairs (`report.more_skipped_kinds` is `true`
     when `skipped_kind_count > EVHOST_MAX_SKIPPED_KINDS`, or when the callback set it; total `report.skipped` above
     16 does not set it by itself).

## What the function table must keep

- `run` returns `EVHOST_OK` after work and sets `ran->steps` to the steps it took, as `evhost_run` does. It returns
  `EVHOST_IDLE` only when no pushed input is still held.
- `evhost_run` alone does not keep the second rule when `evhost_config.wait_kinds` marks a kind. It answers
  `EVHOST_IDLE` while a marked input waits alone, for up to `EVHOST_WAIT_MS` (1,000 ms). When nothing follows it, only
  `evhost_close` would run it, after the questions. So on `EVHOST_IDLE` the callback moves the wall clock of its host
  on by `EVHOST_WAIT_MS`, calls `evhost_run` once more, and passes on that second result. `run_past_wait` in
  `tests/evhandback_kit.c` does this.
- A callback that breaks the second rule gets `EVHANDBACK_NOT_PROVEN`, never `EVHANDBACK_CAN_GO_BACK`, because the
  drain after the push had no step. The drain before the first push keeps work left over from `open` from being taken
  for the input.

## Verdicts

| Verdict | Meaning |
|---|---|
| `EVHANDBACK_CAN_GO_BACK` | every check passed; `report.skipped` holds the total skipped count and `report.skipped_kinds` holds up to `EVHOST_MAX_SKIPPED_KINDS` (16) rows copied verbatim from `old_program->open` without deduplicating `(system, kind)` pairs (`report.more_skipped_kinds` is `true` when `skipped_kind_count > 16` or the callback set it) |
| `EVHANDBACK_NOT_PROVEN` | `input_count` is 0 or below `min_inputs`, or `source_records` is below `min_source_records`, or a program answered `EVHOST_IDLE` without one step after an input was pushed (`host_result = EVHOST_IDLE`, `input_index`) |
| `EVHANDBACK_CANNOT_OPEN` | `new_program` failed `open`, `push`, or `run`; `old_program` failed `push` or `run`; or `old_program->open` failed with a reason other than `EVHOST_UNREAD` (and did not return `skipped_kind_count > 0` with `skipped_kinds == NULL`) |
| `EVHANDBACK_CANNOT_READ` | `old_program->open` returned `EVHOST_UNREAD` (without `skipped_kind_count > 0` and `skipped_kinds == NULL`), or a clean (unpoisoned, non-corrupt) scan of the source or work file found an `rt.step_refused` reason of `0` or above `old_program->max_reason` |
| `EVHANDBACK_DIFFERENT` | `old_program->look` and `new_program->look` gave different answers to a question |
| `EVHANDBACK_ARG` | NULL pointer, missing table callback, same source and work file or `<name>.poisoned` sidecar pair on the same `ports_kfs_t` context, invalid name (NULL, empty, over `RAWFILE_MAX_NAME_BYTES`, starting with `.`, or containing `/`, NUL, or control bytes `< 0x20` or `0x7f`), unaligned or too-small buffer (including smaller than `file.group_max + RAWFILE_COMMIT_BYTES`, with `file_result = RAWFILE_ARG`), `again_count > input_count`, `question_count > EVHANDBACK_MAX_QUESTIONS`, `question_count > 0` with NULL `questions` or `saved_answers`, or `skip_kind_count > 0` with NULL `skip_kinds` |
| `EVHANDBACK_IO` | port failure, poisoned, corrupt, or missing file, other `rawfile_open` failure, malformed `rt.step_refused` payload, `old_program->open` returning `skipped_kind_count > 0` with `skipped_kinds == NULL` (`host_result` is still recorded), failed `look`, oversized answer, or `run` exceeding `EVHANDBACK_MAX_RUN_CALLS` |

## Limits

| Constant | Value |
|---|---|
| `EVHANDBACK_MIN_BUFFER_BYTES` | `RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES` (and `buffer_bytes` must also be at least `file.group_max + RAWFILE_COMMIT_BYTES` for both source and work files) |
| `EVHOST_MAX_SKIPPED_KINDS` | 16 skipped-kind rows copied verbatim into `report.skipped_kinds` without deduplication (higher `skipped_kind_count` is clamped to 16 and forces `more_skipped_kinds = true`; `report.skipped` keeps the returned total) |
| `EVHANDBACK_MAX_UNKNOWN_REASONS` | 16 distinct unknown refusal reasons recorded in `report.unknown_reasons` (extra distinct reasons set `more_unknown_reasons = true`; `report.unknown_refusals` keeps the total) |
| `EVHANDBACK_MAX_QUESTIONS` | 16 questions compared per check |
| `EVHANDBACK_ANSWER_BYTES` | 64 payload bytes per answer |
| `EVHANDBACK_MAX_RUN_CALLS` | 1024 `run` calls per drain: one before the first push, one after each pushed input. A failure in the first one has the index of the first input to push as `input_index` (`input_count` when there is none) |

`report` holds the full skipped-kind and unknown-reason arrays, and `saved_answers` holds up to
`EVHANDBACK_MAX_QUESTIONS` replies (may be NULL when `question_count` is 0); place both in caller-owned static or
heap-free workspace storage rather than on a small stack frame.

## What it does NOT do

- It does not compare answers in full state-diff detail (`evrehearse`).
- It does not choose which recorded file to test.
- It does not start real processes or load `.so` files itself; the caller supplies the two function tables.
- It does not read declarations or lock files; the caller supplies `skip_kinds` and `old_program->max_reason`.
- It does not modify the source file directly (on the same `ports_kfs_t` context, equal names and `<name>.poisoned`
  sidecar pairs are refused with `EVHANDBACK_ARG`; other `rawfile` sidecars such as `<name>.cut` are not checked).
- It does not parse future `rt.step_refused` layouts beyond checking `head.len == sizeof(ev_step_refused)` and reading
  `refused.reason` after copying the payload into `ev_step_refused` with `memcpy`.

## What this check does NOT prove

- It does not prove handback for inputs, event sequences, or refusal reasons that are not in the tested source file
  and input list.
- It does not prove handback after a crash, torn tail, or disk-full error during either program's run.
- It does not prove two real processes or two `.so` builds match when tested only with in-process function tables.
- It does not prove that a skipped kind is harmless, and it does not re-check or deduplicate the returned
  `skipped_kinds` rows against the caller's `skip_kinds` list; distinctness is only guaranteed by the callback (e.g.,
  `evhost_open`). It passes `EVHOST_SKIP_LISTED` and `skip_kinds` to `old_program->open`, relies on that callback to
  reject unlisted kinds, and checks that the tested questions still matched.
- It does not prove that `new_program` obeys `max_reason` when `new_program` returns `EVHOST_OK` without writing the
  refusal record into the work file.
- It does not see a failure inside `close`, which returns nothing. After the new program's `close` only the work file is
  scanned; after the old program's `close` nothing is looked at.
- It does not prove that inputs that may wait behave the same when they share a group with others: each input is run
  before the next one is pushed.
- It trusts `ran->steps`: a callback that counts a step it did not take can hide an input that was not run.
- When `again_count` is 0, it does not test re-delivery of trailing inputs to the old program.
- When `question_count` is 0, it does not compare any answers between the two programs.
- When the source file contains an unknown refusal reason, the check stops before starting `new_program`, so
  `report.unknown_reasons` counts only what stood in the source file, not what `new_program` might have added.

## Tests

| File | Proves |
|---|---|
| `tests/evhandback_verdict_test.c` | `the_same_program_twice_can_go_back`, `a_new_kind_without_a_word_is_found`, `a_new_kind_that_is_declared_unread_passes`, `a_file_too_short_is_not_proven`, `a_different_answer_is_reported`, `a_failed_open_is_reported_with_host_reason`, `trailing_inputs_are_sent_again_to_old_program`, `a_new_program_open_with_skip_none_runs`, `verdict_names_match_every_enum_value`, `poison_sidecar_name_collision_is_refused`, `a_waiting_last_input_is_run_before_the_new_answers`, `a_waiting_input_sent_again_is_run_before_the_old_answers`, `an_input_the_new_program_still_holds_is_not_proven`, `an_input_the_old_program_still_holds_is_not_proven`, `work_left_from_the_open_is_not_taken_for_the_input`, `a_run_that_tells_no_step_is_not_proven`, `a_failed_run_before_the_first_push_is_reported`, `the_old_program_ends_its_work_before_it_is_asked` |
| `tests/evhandback_refusal_test.c` | `an_old_program_cannot_read_an_input_that_was_put_aside`, `a_put_aside_refusal_written_by_new_program_is_found`, `refusal_reason_at_the_limit_passes_and_above_fails`, `zero_refusal_reason_is_refused`, `sixteen_unknown_reasons_fit_and_one_more_sets_the_flag`, `malformed_refusal_record_is_io_error`, `unknown_refusal_yields_to_poison_and_malformed` |
| `tests/evhandback_args_test.c` | `arguments_and_limits_are_checked`, `same_source_and_work_file_is_refused`, `failed_push_run_and_look_are_reported`, `oversized_answer_and_runaway_run_fail`, `corrupt_and_poisoned_files_never_pass`, `buffer_smaller_than_file_copies_in_chunks`, `unread_outside_old_open_is_cannot_open`, `null_work_read_callbacks_are_refused`, `invalid_kfs_names_are_refused`, `larger_group_max_needs_larger_buffer`, `old_open_null_skipped_kinds_is_io`, `skipped_kinds_at_limit_and_above_are_clamped`, `skipped_rows_are_copied_verbatim_without_dedup`, `more_skipped_kinds_tracks_distinct_kinds`, `old_open_gets_skip_list_and_trusts_callback` |

The test pair uses `evhost` with a minimal in-test `ev_application` and `simfs`/`simclock`/`simrng`, so
`EVHOST_SKIP_LISTED`, `EVHOST_SKIP_NONE`, `EVHOST_UNREAD`, `evhost_push`, `evhost_run`, and `evhost_state` are
exercised directly without touching `lib/rt/evhost`.
