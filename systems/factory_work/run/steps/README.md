# factory_work/run/steps: the ids of a run's child steps

A helper of the `run` subsystem (#302). Pure: no I/O, no state. A child step of a run is an ordinary `run.wanted` whose
id carries the run and a field: bit 62 set, the field (1 to 63) in bits 56 to 61, the run id (1 to 2^56 - 1) below. Bit
63 stays clear, so an id with it is never a step.

- `steps_id(run_id, field)`: the id, or 0 for a bad run id or field.
- `steps_field(step)` and `steps_run(step)`: read it back, both 0 when `step` is no step id.
- `steps_is(step, first, last)`: a step whose field is in the range, ends included.

Fields: clone 1 to 7, brief 9 to 14, harvest 16, scan 17, harvest again 18, scan again 19, the agent's words 20,
removal of the agent container 21 and 22, removal of the harvest container 23, publish 24 to 39, pull 40, issues 41,
disk 42, follow 43 to 44, the list of protected files 45, discard 48 to 51. The clone, follow and
brief fields are those of `clone_step_id` and `brief_step_id`, which the test compares.
