# desk work run_plan helper

Stateless planning rules used by `systems/desk/work/run`.
It holds the `run_state` layout for the module, checks step readiness, fills bound type requests,
collects and writes typed preview records, classifies tick stops, and fills stop and readback event payloads.
It holds no writable static data, emits no events, does no I/O, reads no clock, and allocates nothing.

## Functions and failure cases

- `run_plan_bound_ready` and `run_plan_step_runnable` accept a step index inside `step_count` and below 64;
  a bound job requires ready type fields and a ready upload slot.
- `run_plan_frame_ready` accepts only an active capture step with a valid kind.
- `run_plan_locate_step` accepts a move step carrying `WORK_STEP_FLAG_LOCATE`.
- `run_plan_locate_frame_ready` accepts an active locate step in `WORK_PHASE_LOCATE`.
- `run_plan_locate_point_ok` accepts points inside `1280x800`.
- `run_plan_submit_step` is true while waiting for readback or on a submit step.
- `run_plan_stop_matches` accepts a zero job or run id, or the active run and job ids.
- `run_plan_bound_type` fills a blob type request from the bound field; missing or short fields return false.
- `run_plan_typed_begin` collects typed and upload fields up to the current step, at most 12 records.
- `run_plan_typed_write` writes `count` records of 40 bytes; a buffer shorter than that returns false.
- `run_plan_wanted_problem` returns 0 or one `WORK_REJECT_*` reason.
- `run_plan_build_started` fills a `work.run_started` payload.
- `run_plan_readback_wait_limit` returns 600 by default and the stored limit when it is 1..86400.
- `run_plan_verify_timeout_limit` returns 5 by default and the stored limit when it is 1..60.
- `run_plan_work_tick_action` and `run_plan_clock_tick_action` return 0 continue, 1 handled, or 2 stop;
  verify timeout in `WORK_PHASE_LOCATE` stops with `WORK_STOP_CONTROL_MISSING`.
- `run_plan_stop_gate` returns the prepare-only, dry-run or gate-closed stop specification.
- `run_plan_stop_refusal` returns unknown at or after submit, otherwise stopped.
- `run_plan_preview_stop` fills the detail and stop specification for a preview failure.
- `run_plan_reject_event` fills a zeroed `work.rejected` payload.
- `run_plan_step_ended_for_stop` and `run_plan_run_ended_for_stop` fill stop payloads, clamping the step to 63.
- `run_plan_readback_ended` fills the read-back end payload; out-of-range reasons fall back to none or person.

## Files

| File | Content |
|---|---|
| `run_plan.h` | public state, types, constants and functions |
| `src/run_plan_request.c` | readiness, matching and bound type requests |
| `src/run_plan_typed.c` | typed preview collection and record writing |
| `src/run_plan_state.c` | wanted checks, tick stops, stop and readback payloads |
| `tests/` | unit tests and a fuzz target for stored step and field bytes |
