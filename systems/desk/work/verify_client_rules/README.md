# desk work verify_client_rules helper

Stateless rules and wire helpers used by `systems/desk/work/verify_client`.
It validates verify events, playbook scans, screen and control payloads, limits and request envelopes.
It also maps driver outcomes, extracts answer bodies and builds the control refused reply fields.
It holds no writable static data, emits no event, folds no state, performs no I/O and calls no module.
Its sources use the work catalog and the library catalogs and contracts for types and constants only.

## Limits and failure cases

- Landmark playbooks hold 8 entries; the cursor wraps at 8.
- Request tail bytes are at most 8,192; answer body bytes are at most 65,536.
- Timeout ticks default to 5 and accept 1..60; other values use the default.
- Screen records are 1..128; control records are 0..64 valid step indices.
- `verify_client_rules_bytes_zero` accepts a null pointer only at count 0.
- `verify_client_rules_add_sat` and `verify_client_rules_bump` saturate at `UINT32_MAX`.
- `verify_client_rules_request_next` refuses `UINT64_MAX` and a null output.
- `verify_client_rules_control_u16` returns 0 above 65,535.
- `verify_client_rules_blob_bytes` leaves its output unchanged on a missing blob.
- `verify_client_rules_frame_blob_bytes` refuses 0 bytes or more than its maximum.
- `verify_client_rules_field_blob_bytes` accepts 0 bytes and refuses more than its maximum.
- `verify_client_rules_build_valid` requires the text part sum to equal the tail length.
- `verify_client_rules_body_of` and `verify_client_rules_answer_body` refuse a missing blob,
  a truncated tail, a body above the maximum and a non-OK driver outcome.

## Files

| File | Content |
|---|---|
| `verify_client_rules.h` | public rules, limits and plain input structs |
| `src/verify_client_rules_checks.c` | validation, arithmetic, control and landmark rules |
| `src/verify_client_rules_wire.c` | blob, request envelope, answer body and outcome rules |
| `tests/verify_client_rules_checks_test.c` | one behaviour test per validation and rule function |
| `tests/verify_client_rules_wire_test.c` | one behaviour test per wire and reply helper |
| `tests/verify_client_rules_fuzz.c` | arbitrary bytes through every helper |
