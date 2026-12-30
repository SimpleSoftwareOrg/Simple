# evtake: accept the records of a step worked out elsewhere

`evtake` lets an application stay the only writer of its events when another version worked out a step. Given a
built plan (`lib/rt/evplan`), the step input as the app stores it (`evstep_input`), and the bytes of the records
that came back, `evtake_take` checks every rule first and only then folds every record into the system's states
with `evstep_head_of` and `evstep_fold` and copies the bytes into the group area with `memmove`.

The module is pure: no I/O, no allocation, no writable static data, and no recursion. It depends on
`lib/rt/evplan`, `lib/rt/evcat`, `lib/rt/evstep`, and `lib/rt/rawfile`.

## Checks (in order, before any copy or fold)

A refusal leaves `area->bytes`, `area->used`, and every state untouched. `report->record` is the 0-based index of
the failing record, or `EVTAKE_NO_RECORD` (`0x7FFFFFFF`) when the refusal is not about one record. `report->kind`
is the failing record's kind when known, else `EV_NO_KIND`.

| # | Check | Refuses when | Answer (`evtake_rc`) | Test |
|---|---|---|---|---|
| 1 | Arguments | NULL `args`/`plan`/`input`/`area`/`bytes`, unbuilt plan, unknown system, `seq` 0 or `seq > UINT64_MAX - EV_MAX_STEP_BYTES`, `bytes_len > EV_MAX_STEP_BYTES`, origin system 0 or own system, NULL payload with `len > 0`, `len > EV_MAX_PAYLOAD_BYTES`, `area->used` not a multiple of 8, `used > cap`, non-zero `input->head.reserved` | `EVTAKE_ARG` | `evtake_args_test` |
| 2 | Input kind | input kind missing from the system, lacks `EVPLAN_INPUT` (driver), or lacks `EVPLAN_ROUTED_IN` and is not `rt.step_refused` (routed) | `EVTAKE_NOT_INPUT` | `evtake_args_test` |
| 3 | Input payload | `input->payload` fails `evcat_layout`, or `evcat_values` when `input->stored` is false | `EVTAKE_INPUT_INVALID` | `evtake_args_test` |
| 4 | Byte bound | `bytes_len` exceeds `evplan_step_bound(plan, system, kind, origin != NULL)` | `EVTAKE_BOUND` | `evtake_limits_test` |
| 5 | Framing and sum | `bytes_len == 0`, `bytes_len` not a multiple of 8, or `rawfile_parse` fails on any record (size, type, zero fields, padding, CRC-32C) | `EVTAKE_FRAMING` | `evtake_checks_test` |
| 6 | Input match | record 0 is not byte for byte the expected stored input record (`EVENT` or `RECEIVED`, system, size, origin, head with `reserved == 0` and `cause == 0`, payload, zero padding, CRC-32C) | `EVTAKE_INPUT_MISMATCH` | `evtake_checks_test` |
| 7 | System | a record's `system` is not `input->system + 1` | `EVTAKE_SYSTEM` | `evtake_checks_test` |
| 8 | Record type | a record after index 0 is not `RAWFILE_EVENT` | `EVTAKE_TYPE` | `evtake_checks_test` |
| 9 | Sequence | a record's `head.seq` is not `input->head.seq + index` | `EVTAKE_SEQUENCE` | `evtake_checks_test` |
| 10 | Cause | a record after index 0 has `cause < input->head.seq`, `cause >= record.head.seq`, or `cause < previous_cause` (decreasing `cause` runs after checks 13 and 14) | `EVTAKE_CAUSE` | `evtake_checks_test` |
| 11 | Time | a record's `head.time_us` differs from `input->head.time_us` | `EVTAKE_TIME` | `evtake_checks_test` |
| 12 | Version | a record's `head.reserved` is not 0 | `EVTAKE_VERSION` | `evtake_checks_test` |
| 13 | Known kind | a record's `head.kind` has no entry in the system's catalogs | `EVTAKE_KIND` | `evtake_checks_test` |
| 14 | Emitted flag | a record after index 0 has a kind without `EVPLAN_EMITTED` (including `rt.step_refused`) | `EVTAKE_NOT_EMITTED` | `evtake_checks_test` |
| 15 | Emit count | for a record after index 0, more records of its kind share its `cause` than the handlers of that parent record declare (including 0 when the parent's handlers do not emit that kind) | `EVTAKE_TOO_MANY` | `evtake_limits_test`, `evtake_cascade_test` |
| 16 | Layout | a record after index 0 fails `evcat_layout` | `EVTAKE_LAYOUT` | `evtake_checks_test` |
| 17 | Values | a record after index 0 fails `evcat_values` | `EVTAKE_VALUES` | `evtake_checks_test` |
| 18 | Area room | `area->cap - area->used < bytes_len` | `EVTAKE_NO_ROOM` | `evtake_limits_test` |

For check 15, emit slot kinds are relocated with the emitting instance's `slots` table, and counts per `cause` are
kept in a 16-entry cache on the stack with a bounded scan over the current `cause` run if a parent emits more
than 16 distinct kinds.

## Limits

- `bytes` must be 8-aligned (enforced by `rawfile_parse` under check 5, `EVTAKE_FRAMING`), and `bytes_len` must be a
  multiple of 8. `area->bytes` alignment is a caller precondition; `evtake` avoids pointer-to-integer casts and
  folds from `bytes` before calling `memmove` into `area->bytes`.
- `EVTAKE_NO_RECORD` is `0x7FFFFFFF`.
- Total bytes are checked against `evplan_step_bound` in 64 bits. The `bytes` of a single emit row are not checked on
  their own: `evstep` held them when the step ran, and here the bound of the whole step stands.
- `evtake` accepts only completed (un-refused) steps: an emitted `rt.step_refused` record (after index 0) is refused
  by check 14 because it is not `EVPLAN_EMITTED`. A routed `rt.step_refused` is a valid input (record 0).
- `report` may be NULL; when non-NULL it is filled on every call.
- A sequence number `input->head.seq` is accepted up to `UINT64_MAX - EV_MAX_STEP_BYTES`, matching `evstep`.

## What it does NOT do

- It does not ask another process, wait for an answer, or stamp the version number (`head.reserved`). The caller
  stamps the version number after `evtake_take` accepts the step.
- It does not call handlers, run `evstep_run`, or write files.
- It does not prove that the answer is right for the input. That is what comparison replay is for.
- It does not accept a kind that the running program lacks in its catalog: a new kind rolls out in two releases
  (first a version that can read it, then one that writes it).
- It does not accept a record with out-of-order `cause` or an emitted `rt.step_refused` record (after index 0).
- It does not check `evcat_values` on a `stored` input (matching `evstep`).
- When a step is accepted, the states are what a restart from the file would give (each record is folded with
  `evstep_head_of`, so `head.reserved` is 0 and a routed input folds with `cause = origin.seq`; only a
  routed `rt.step_refused` folds with `cause` 0).

## Tests and fuzz target

- `tests/evtake_args_test.c`: checks 1 to 3 and boundary cases (`seq`, `bytes_len`, `used`, alignment, overlap,
  `stored`, a routed `rt.step_refused` input).
- `tests/evtake_cascade_test.c`: check 15 per parent, with a step whose own records are handled in the same system:
  the cascade taken equals the cascade run, one parent over its own limit, a kind that its parent does not declare.
  Also totals at both ends of `int64_t`: the values are valid, so the step is taken, and the books of the test
  modules add in unsigned arithmetic and go around, so that a fold stays a function of the events.
- `tests/evtake_checks_test.c`: checks 5 to 14, 16, and 17, one test per check comparing states, area, and `used`
  byte for byte with those before.
- `tests/evtake_limits_test.c`: checks 4, 15, and 18 (`more_records_than_declared_are_refused`, byte bound at and
  past the limit, area room at and past the limit, slot-relocated emits, and >16 distinct kinds per cause,
  for the first and for a second parent).
- `tests/evtake_step_test.c`: `a_taken_step_equals_a_run_step` (10,000 random steps of the demo-like app, cascades
  and routed refusals among them) and `one_wrong_byte_changes_nothing` (every byte of a sample flipped,
  unresealed and resealed).
- `tests/evtake_fuzz.c`: mutates bytes of real steps; unresealed unchanged accepted bytes match the real step byte
  for byte, while multi-byte unresealed CRC-32C collisions and resealed accepted bytes pass `rawfile_parse`,
  `evplan_kind_of`, `evcat_layout`, and `evcat_values` and fold to the same states as folding the area from
  scratch (diverging from the lead's note because CRC-32C is linear over GF(2) and `evtake` does not prove
  handler execution). Refusals leave area, `used`, and states untouched.
