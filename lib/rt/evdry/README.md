# evdry: try one step of a system version without keeping it

`evdry` holds one version of one system over a caller-supplied twin view of its states (`lib/io/posix_twin` or any
pair of `begin`/`forget` callbacks). It grafts the system with `evgraft`, synthesizes a stand-in peer system for its
foreign catalog and routes, builds strict `evplan` plans over the true and trial views, and runs single steps with
`evstep_run`.

Who writes the true view: only `evdry_take` and `evdry_add` fold records into the true view (and `evdry_open` and `evdry_clear`
reset it to the system's initial bytes and zeroes).

Who writes the trial view: only inside `evdry_try` does `evstep_run` write to the trial view returned by `twin.begin`,
and `evdry_try` calls `twin.forget` before returning, unless `twin.begin` gave no view.

The module is pure: no allocation, no writable static data, no I/O, and no dependency on `lib/io/posix_twin`. It
depends on `lib/rt/evcat`, `lib/rt/evcontract`, `lib/rt/evdecl`, `lib/rt/evgraft`, `lib/rt/evplan`, `lib/rt/evstep`,
`lib/rt/evwire`, and `lib/rt/rawfile`.

An open `evdry` must stay where it is in memory: its plans point into it.

## Operations

- `evdry_need(args, need, report)`: validates `args->system` (and optional `args->apps`) via `evgraft_need`, counts
  the stand-in peer entries, inputs, outlets, and routes, and returns exact `table_bytes`, `state_bytes`, `kinds`,
  `refs`, and `instances` needed by `evdry_open`.
- `evdry_open(dry, config, report)`: validates arguments, alignment, limits, and buffer sizes before writing; grafts
  `config->system` into `config->table_mem` and `config->twin.true_base`; builds a stand-in peer system for
  `foreign` entries (when present or when `system_index == 1`); and builds strict `evplan` plans (`true_plan` and
  `trial_plan`). Sets `next_seq` to `1`.
- `evdry_take(dry, record)`: checks `record` (`RAWFILE_EVENT` or `RAWFILE_RECEIVED`, `record->system == dry->system + 1`,
  valid `origin.system` for `RAWFILE_RECEIVED`, `record->head.seq == dry->next_seq`, `record->head.len <= EV_MAX_PAYLOAD_BYTES`,
  known kind, and `evcat_layout == EVCAT_VALID`) before folding. Folds immediately into the true view with
  `evstep_head_of` and `evstep_fold` without waiting for a group close, and advances `next_seq` by 1. On any refusal,
  nothing in the true view or `dry` changes.
- `evdry_skip(dry, record)`: the number of the record counts, its content does not: checks what `evdry_take` checks but the
  payload, folds nothing and advances `next_seq` by 1.
- `evdry_add(dry, record)`: folds a record that is not in the file, such as one that a try made: checks what `evdry_take`
  checks but `head.seq`, folds it and leaves `next_seq` as it is. Its `head.seq` may be one that the file uses as well.
- `evdry_try(dry, input, area, result)`: refuses if closed, spoiled, wrong `input->system`, or NULL arguments; calls
  `twin.begin`; checks `trial_base` alignment and rebases `trial_plan` onto `trial_base` when the address changed;
  runs `evstep_run` against `trial_plan` (writing the trial view, `scratch`, optional `pages`, `area`, and `result`);
  and always calls `twin.forget` after a view was given (also when `evstep_run` refuses or returns an error). If
  `twin.forget` fails, marks `dry` as spoiled and returns `EVDRY_TWIN`. Never modifies the true view or `next_seq`.
- `evdry_clear(dry)`: refuses if closed or spoiled; zeroes the entire `true_base` view up to `view_bytes`, restores
  each instance's initial bytes via `evplan_clear_states`, clears `trial_base`, restores `trial_plan` pointers to
  `true_base`, and resets `next_seq` to `1`.
- `evdry_close(dry)`: marks `dry` closed and clears `built` flags on both plans. Does not close the caller's twin.
- `evdry_next_seq(dry)`, `evdry_system(dry)`, `evdry_plan(dry)`, `evdry_state(dry, selector, bytes)`,
  `evdry_result_name(result)`.

## In the place of an application

When `config->application` is given, `config->system` is its system `system_index`, and nothing is grafted or stood in:
both plans are built over the whole application, with its real routes. Then the states of this system, and the reads
between its instances, are moved from the places that the application declares into the twin, and get their initial
bytes there. Opening also puts the first bytes into the declared places of all systems, because `evplan_build` does so:
never open it in a program that runs this application. After that the declared places are not written. `table_mem` and
`apps` are not needed. Take this way for an application that is linked in: its instances carry a `state`, which
`evgraft` refuses, and a route may lead into or out of a kind of a system's own catalogs, which no stand-in can know.
The other way is for one system that was built apart.

## Stand-in peer and `system_index`

- When `system->foreign` is non-NULL, `evdry` scans the grafted system's handlers, emits, folds, and inputs (resolving
  slot kinds via `evwire_slot_kind`) and creates a stand-in peer system named `standin` with one catalog
  `standin.peer` (scope 1, zero instances).
- Each foreign entry emitted by the system or listed in `system->inputs` gets a route `system -> peer` and an outlet
  on `peer`.
- Each foreign entry handled or folded by the system gets a route `peer -> system` and an input on `peer`.
- When `config->application == NULL`, `config->system_index` selects `0` or `1` (refuses values `> 1` with `EVDRY_ARG`).
  When `system_index == 0` and `system->foreign == NULL`, the stand-in app contains only the system (`system_count == 1`).
  When `system_index == 1` or `system->foreign != NULL`, `system_count == 2` with the peer in the other slot.
  When `config->application != NULL`, `system_index` must be `< application->system_count` (with
  `application->systems != NULL` and `application->system_count <= EV_MAX_SYSTEMS`) and match
  `application->systems[system_index] == config->system`.
- `config->apps` and `config->app_count` are optional (`NULL`, `0`). When supplied, `evgraft_graft` also checks
  every shared entry hash against `apps`.

## Twin contract and self-addresses

- The caller provides `twin.true_base`, `twin.view_bytes`, `twin.begin`, `twin.forget`, and `twin.context`.
- `twin.true_base` and any `trial_base` returned by `twin.begin` must be aligned to `EV_ALIGN` (8 bytes).
- A state that holds an address of itself breaks the twin view because a pointer stored in state points at the true
  view even when read through the trial view (see `lib/io/posix_twin/README.md`). States with folds must keep offsets,
  not addresses. `evdry` cannot detect an address stored into state at run time.
- When `twin.forget` returns `false`, `evdry` sets `spoiled = true` and refuses all subsequent `evdry_try` and
  `evdry_clear` calls with `EVDRY_SPOILED` until `evdry_close`.

## Result codes

| Code | Meaning |
|---|---|
| `EVDRY_OK` | Succeeded. |
| `EVDRY_REFUSED` | `evdry_try` ran `evstep_run`, which refused the step and wrote a refusal record into `area`; `twin.forget` succeeded. |
| `EVDRY_ARG` | NULL required pointer, closed handle, unaligned buffer, `system_index > 1` (when `application == NULL`) or invalid `application`/`system_index` checked by `evdry_place_holds` (`systems == NULL`, `system_count > EV_MAX_SYSTEMS`, `system_index >= system_count`, or `systems[system_index] != system`), invalid `origin.system`, or `evstep_run` returned `EVSTEP_ARG`. (Other malformed `application` declarations rejected by `evplan_need` return `EVDRY_LIMIT`.) |
| `EVDRY_SYSTEM` | `record->system != dry->system + 1` or `input->system != dry->system`. |
| `EVDRY_RECORD_TYPE` | `evdry_take`, `evdry_skip` or `evdry_add` received a record other than `RAWFILE_EVENT` or `RAWFILE_RECEIVED`. |
| `EVDRY_SEQUENCE` | `record->head.seq != dry->next_seq` or `dry->next_seq == UINT64_MAX`. |
| `EVDRY_UNKNOWN_KIND` | `evdry_take` received a kind absent from the system's catalogs. |
| `EVDRY_NOT_INPUT` | `evdry_try` received a kind that is not a valid input (`EVSTEP_NOT_INPUT`). |
| `EVDRY_INVALID` | Payload length or layout failed `evcat_layout` (or `evcat_values` in `evdry_try` when `stored == false`). |
| `EVDRY_NO_ROOM` | Output `area` lacks room for the step reservation (`EVSTEP_NO_ROOM`). |
| `EVDRY_LIMIT` | Stand-in counts above `EV_MAX_INPUTS`/`EV_MAX_OUTLETS`/`EV_MAX_ROUTES`/`EV_MAX_LIBRARIES`, invalid foreign entry prefix length, record or peer budget above `EV_MAX_PAYLOAD_BYTES`/`EV_MAX_STEP_BYTES`/`EV_MAX_INBOX_BYTES`, or size/plan-count overflow. In `application != NULL` mode, any `evdry_place_need` failure returns `EVDRY_LIMIT`, including malformed declarations rejected by `evplan_need` (such as `subsystems == NULL` with nonzero count or `instances[i].module == NULL`), counts above `evdecl.h` caps, or `kinds`/`refs`/`state_bytes` overflow. (Counts checked by `evgraft_need` return `EVDRY_GRAFT`.) |
| `EVDRY_MEMORY` | `table_bytes`, `twin.view_bytes`, or `evplan_tables` capacities are smaller than `evdry_need`. |
| `EVDRY_GRAFT` | `evgraft_need` or `evgraft_graft` failed (`report->graft` holds the details). |
| `EVDRY_PLAN` | `evplan_build` failed (`report->plan` and `report->wiring` hold the details). |
| `EVDRY_TWIN` | `twin.begin` returned `NULL`, returned an unaligned pointer, or `twin.forget` returned `false`. |
| `EVDRY_SPOILED` | An earlier `twin.forget` failed; `evdry_try` and `evdry_clear` refuse until closed. |

## Limits

- Only one system per `evdry` instance.
- When `config->application == NULL`, `system_index` must be `0` or `1`; when `config->application != NULL`, `system_index`
  must be `< application->system_count` (at most `EV_MAX_SYSTEMS - 1`) with `application->systems[system_index] == config->system`.
- Foreign stand-in inputs and outlets are bounded by `EV_MAX_INPUTS` (256) and `EV_MAX_OUTLETS` (256); routes by
  `EV_MAX_ROUTES` (512); prefix libraries by `EV_MAX_LIBRARIES` (16).
- `next_seq` starts at `1` and refuses `UINT64_MAX` so `next_seq + 1` never wraps.
- `evdry_take` checks `evcat_layout` only (not `evcat_values`), matching `evstep` and `evreplay` for stored records.
- `evdry_open` requires `twin.view_bytes >= need.state_bytes` and `table_bytes >= need.table_bytes`. It checks
  `evgraft` and `evdry_need` before writing; if `evplan_build` fails after grafting, `table_mem` and `true_base` may
  already hold the grafted bytes and `dry->open` stays `false`.
- `evdry_try` writes to the trial view returned by `twin.begin` (via `evstep_run`), to the caller's `scratch` buffer
  (via `evstep_run`, which zeroes all `scratch_bytes` when `check_states` is true or the module's `scratch_bytes`
  otherwise, and lets handlers write via `ev_scratch`), to `dry` (`trial_plan` and `trial_base` on rebase, and
  `spoiled` when `twin.forget` returns `false`), to `pages` (when `check_states` is true and `pages` are supplied),
  and to `area` and `result`; never to the true view or `next_seq`. `area` and `payload` rules follow `evstep_run`.
- `evdry` copies `ev_system` declarations and `initial` bytes via `evgraft`, and does not copy code or text strings.

## What it does NOT do

- It does not handle inputs put aside because they ended the program (`evstep_is_aside`, #1442).
- It does not compare two versions' output bytes or count differences; callers run two `evdry` instances side by side.
- It does not open files, sockets, shared objects, or `posix_twin` mappings directly.
- It does not undo a fold from `evdry_take`; call `evdry_clear` and fold again from the file.
- It does not hold more than one system in one `evdry` object.
- It does not stamp a version number (`head.reserved`) onto records.
- It does not measure time; the caller measures tries with its own clock.
- It does not detect pointers into the true view written into state at run time.

## Tests and fuzz target

- `tests/evdry_try_test.c`: `a_try_leaves_the_true_state_untouched` (every handler in the demo app table, counted),
  refused try (`EVDRY_REFUSED` and `EVDRY_NOT_INPUT`), largest-group try, two tries in a row, `check_states = true`
  catching a const-cast write, `try_writes_scratch_and_keeps_next_seq`, and dynamic `trial_base` rebasing. Tests use a copying twin inside `tests/evdry_kit.c`
  because `evborders` forbids `lib/rt` targets from depending on `lib/io/posix_twin`.
  (Real `ptwin_open_real` was exercised in a standalone `one run` benchmark outside `c_test`.)
- `tests/evdry_take_test.c`: `a_step_of_an_open_group_counts_at_once`, `a_gap_in_the_numbers_is_refused` (0, too small,
  too large, `UINT64_MAX`, duplicate), `a_refused_take_leaves_state_and_seq_unchanged` (wrong system, wrong type, bad
  origin, unknown kind, bad layout), `after_clear_it_equals_a_fresh_one` (whole `true_base`, `evdry` struct,
  `trial_tables.instances`, and `trial_base`), and `take_uses_evstep_head_of` (`head->reserved == 0` and
  `head->cause == origin.seq` across fold sites).
- `tests/evdry_add_test.c`: a skipped record moves the number and no state, an added one the state and no number, and what
  each of the two refuses.
- `tests/evdry_replay_test.c`: `the_stored_code_tries_what_is_stored` (0 differences over a recorded demo sequence),
  `an_early_difference_does_not_spread` (wrong second table wrong once -> exactly 1 difference), and
  `a_state_with_another_layout_is_folded_from_the_file` (larger reordered v2 state folded from v1 records).
- `tests/evdry_args_test.c`: NULL args, closed handle, unaligned buffers, `system_index > 1`, `system_index == 1`,
  system without foreign catalog, bidirectional foreign entry, `apps` hash mismatch, wrong `input->system`, twin
  `begin` NULL, unaligned `trial_base`, `forget` failure poisoning into `EVDRY_SPOILED`.
- `tests/evdry_limits_test.c`: exact `evdry_need` sizes (including `evdry_solo_kiosk` at `system_index == 1`), 1 byte
  below `table_bytes`/`view_bytes`, 1 slot below `evplan_tables` capacities, `system.input_count` at `EV_MAX_INPUTS`
  and one above (`EVDRY_GRAFT`), consumed foreign entries at `EV_MAX_INPUTS` and one above (`EVDRY_LIMIT`), foreign
  prefix libraries at `EV_MAX_LIBRARIES` and one above (`EVDRY_LIMIT`), emitted foreign outlets at `EV_MAX_OUTLETS`
  and one above (`EVDRY_LIMIT`), emit-only and bidirectional foreign outlets >= 120 bytes, `next_seq` at `UINT64_MAX`,
  and NULL `report`.
- `tests/evdry_place_test.c`: `application != NULL` mode, route-only kinds, exact `evdry_need`, wrong `system_index`,
  third system in place, and malformed `application` declarations (`subsystems == NULL` with nonzero count and
  `instances[0].module == NULL`) returning `EVDRY_LIMIT`.
- `tests/evdry_fuzz.c`: fuzzes `evdry_take` and `evdry_try` over mutated records and inputs, checking that refusals
  leave true state and `next_seq` unchanged and tries leave true state unchanged.
