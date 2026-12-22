# factory_work/run/clone: the step ids and outputs of a run's clone

A helper of the `run` subsystem (#301). Pure: no I/O, no allocation. `run.clone` and the run benches use it; the
app builds the seven process-driver rows from `apps/factory/clone_rows`, whose row names a test checks against these.

- `clone_programs`: the row names `git-clone`, `git-sparse`, `git-switch`, `git-unremote`, `git-base`, `du-size`,
  `git-gate`, in step order (`CLONE_STEP_COPY` 0 to `CLONE_STEP_GATE` 6). `clone_head` is `HEAD`, the revision when no base was
  asked.
- `clone_step_id(run_id, step)`: bit 62 set, step + 1 in bits 56 to 61, the run id (1 to 2^56 - 1) below.
  `clone_is_step`, `clone_step_of` and `clone_target_of` read it back. Bit 63 stays clear, so `run.keep` counts a
  step as an ordinary run.
- `clone_hex_ok` (40 lower-case hex) and `clone_size_of` (the leading number of `du -s` output, before the tab).
