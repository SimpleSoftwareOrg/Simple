# desk work run_rules helper

Stateless step and playbook rules used by `systems/desk/work/run`.
It holds the closed field and key tables, playbook validation, tick arithmetic, stop and answer
classification, media path checks, and the packers for playbook steps and step modifiers.

## Limits and failure cases

- Playbook step count is 1 to 64 (`WORK_STEPS_MAX`); step bytes are 120 (`WORK_STEP_BYTES`).
- Field references match the closed work field names only; upload slots are `image_1` to `image_4`.
- Key chords allow a single key without modifiers, or Shift with Tab only.
- Media directories start with `/`, have no trailing slash, and contain no control or `..` bytes.
- Packing returns 0 on a null argument, bad count, bad step, or a buffer too small.
- Key codes are local limits; `systems/desk/work/run` pins them to the guest catalog by static assertions.
- The helper depends only on the work catalog of its subsystem and on no module.
- No allocation, writable static data, no I/O, and no module state.

Tests: `tests/run_rules_values_test.c`, `tests/run_rules_fields_test.c`, `tests/run_rules_playbook_test.c`,
`tests/run_rules_pack_test.c`, and fuzz target `tests/run_rules_fuzz.c`.
