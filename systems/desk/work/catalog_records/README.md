# desk work catalog records helper

Header-only helper for `systems/desk/work` that holds the run and verify record layouts, their enumerations,
size constants, fixed struct definitions, and their `_Static_assert` layout checks.
The work catalog package defines the matching entries and lock and re-exports this header.

## Limits and layouts

- The run and verify layouts describe entries 0..24 of the work catalog scope.
- Fixed sizes are 120 bytes for `work_step`, 112 for `work_run_started`, 104 for `work_run_wanted`,
  80 for `work_preview_asked`, `work_gate_result`, and `work_readback_ended`, 56 for `work_frame_removed`,
  48 for `work_playbook_loaded`, `work_verify_asked`, `work_verify_answered`, `work_run_ended`,
  `work_preview_fields`, `work_preview_ended`, `work_readback_loaded`, `work_readback_started`,
  and `work_verify_usage`, 40 for `work_gate_opened`, `work_gate_refused`, `work_typed_content`,
  `work_field_ref`, and `work_step_classes_set`, 24 for `work_retention_set`, 16 for `work_step_started`,
  `work_step_ended`, `work_rejected`, and `work_readback_address`, 8 for `work_tick`, and 1 for `work_step_class`.
- Playbook and read-back steps are 1..64 and 1..16 records of 120 bytes.
- Preview fields are 1..12 records of 40 bytes; step classes are 1..64 records of 1 byte.
- Retained spans are 3,600..2,592,000 seconds short and 604,800..63,072,000 seconds kept.
- It holds no functions, state, I/O, or allocation and depends on no other package.
