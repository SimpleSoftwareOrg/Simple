# desk work verify_rules helper

Stateless validation, matching, packing and limit arithmetic used by `systems/desk/work/verify`.
It holds the preview field and typed-field rules, the read-back step rules and packers, the retry and
spacing limits, the tick and mask helpers, and the closed read-back field reference table.

## Limits and failure cases

- Preview field count is 1 to 12 (`WORK_PREVIEW_FIELDS_MAX`); field codes are 1 to 10 (`WORK_FIELD_MAX`).
- Preview tail bytes are exactly 40 (`WORK_FIELD_REF_BYTES`) per field; duplicate codes are refused.
- Typed fields are at most 12 (`WORK_TYPED_FIELDS_MAX`) and 40 bytes (`WORK_TYPED_FIELD_BYTES`) each.
- Read-back steps are 1 to 16 (`WORK_READBACK_STEPS_MAX`) and 120 bytes (`WORK_STEP_BYTES`) each.
- Read-back steps with `WORK_STEP_FLAG_SUBMIT` are refused; address step must be below step count.
- Read-back tries default to 3 with max 16; spacing defaults to 60 ticks with max 3600.
- Read-back field references are `title` to `event_url` for type steps and `image_1` to `image_4` for uploads.
- Packing returns 0 on a null argument, bad count, bad record, bad step index, or a buffer too small.
- Typed diff returns false on a null argument or typed field list; otherwise it reports the first differing
  pair index and field code, or the extra field on a length difference.
- Tick addition saturates at `UINT32_MAX`; a fresh clock wait counts as one tick.
- The helper depends only on the work catalog of its subsystem and on no module.
- No allocation, writable static data, I/O, and no module state.
