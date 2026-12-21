# desk work screen_rules helper

Stateless rules for the local screen checks of one step, used by `systems/desk/work`.
It validates a `work.screen_checks_loaded` record set, selects a step's `hash` then `crop` record,
builds one `framecheck.wanted`, and classifies a `framecheck.done` outcome into the next action.
It holds no state, emits no events, does no I/O, reads no clock, and allocates nothing.
Its sources use the work catalog and the framecheck catalog for types and constants only, as ruling BU1b requires.

## Functions

- `screen_rules_valid(fixed, records, count, step_count)` accepts `count` 1..128, a matching
  `record_count`, zero reserved bytes, records in strictly ascending `(step_index, kind)` order,
  the catalog's record value rules, and every `step_index` below `step_count`.
- `screen_rules_first(records, count, step_index, &position)` selects the step's `hash` record when
  present, otherwise its `crop` record; `position` is the record array index.
- `screen_rules_next(records, count, position, &next_position)` moves from a `hash` record to the
  same step's `crop` record; a crop or a step without a following crop returns false.
- `screen_rules_wanted(record, frame_hash, request_num, &wanted)` fills the rectangle, kind,
  `tol_pct`, `delta`, `ref_hash` and `frame_hash` of a `framecheck_wanted` and zeroes its reserved bytes.
- `screen_rules_after(outcome, has_next_local, question_code)` returns the next action code.

## Decision table

| `outcome` | `has_next_local` | `question_code` | Result |
|---|---|---|---|
| `MATCH` (1) | any | any | `SCREEN_RULES_PASS` (1) |
| any other value, including 0, 2..7 and 8..255 | true | any | `SCREEN_RULES_NEXT_LOCAL` (2) |
| any other value | false | not `WORK_QID_NONE` (0) | `SCREEN_RULES_ASK_MODEL` (3) |
| any other value | false | `WORK_QID_NONE` (0) | `SCREEN_RULES_ANSWER_NO` (4) |

An error outcome falls back instead of stopping. The model is the stricter path: if a local check
cannot be trusted, asking the vision model or a person still requires the screen answer to pass.
A refused crop blob or a damaged record is caught when the playbook checks are loaded, before a step
runs, so it never reaches a later local check or a model fallback.

## Limits and failure cases

- Record count is 1..128 (`WORK_SCREEN_CHECKS_MAX`); `count == 0`, `count > 128` and a null array
  or header are refused.
- Every rectangle is non-empty, inside `1280x800`, and a hash record has `tol_pct` and `delta` zero;
  a crop record has `tol_pct` at most 100.
- `screen_rules_first` and `screen_rules_next` refuse a null pointer, a count outside 1..128, and a
  position outside the array; they leave the output unchanged on false.
- `screen_rules_wanted` refuses a null argument or a record that the catalog's value rules reject,
  and leaves `wanted` unchanged on false.
- `screen_rules_after` accepts every `uint8_t` outcome; only `MATCH` (1) passes.
- The helper calls no catalog function or table because ruling BU1b reserves those for modules; it
  applies the same record value rules through the catalog's types and constants.

## Files

| File | Content |
|---|---|
| `screen_rules.h` | public functions and result codes |
| `src/screen_rules.c` | validation, selection, request fill and outcome classification |
| `tests/screen_rules_valid_test.c` | validity accepted edges and refusals |
| `tests/screen_rules_order_test.c` | first and next for hash, crop, both, none, first and last step |
| `tests/screen_rules_wanted_test.c` | byte-pinned request and refusals |
| `tests/screen_rules_after_test.c` | every decision table row |
| `tests/screen_rules_fuzz.c` | arbitrary record bytes through valid, first, next and wanted |
