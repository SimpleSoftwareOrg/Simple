# desk work catalog bridge helper

Header-only helper for `systems/desk/work` that holds the guest console bridge and internal seam event kinds,
size and limit constants, fixed record layouts, and their layout checks.
The work catalog package defines the matching entries and lock and re-exports this header.

## Limits and layouts

- Bridge kinds are entries 31..38, 59..62, 77, and 78 of the work catalog scope (`WORK_BRIDGE_SCOPE` = 2).
- Seam kinds are entries 39..42 and 63 with scope `WORK_SEAMS_SCOPE` = 2.
- Guest text tail is at most 2048 bytes; input refusal reasons are 1..12; screen refusal reasons are 1..9.
- Screen frame bytes are at most 16777216; frame dimensions are 1..16384; `short_lived` is 0..1.
- Fixed sizes are 16 bytes for click and move wanted and monitor down, 8 bytes for type, key, screen wanted,
  input refused, screen refused, console locked, and input done, 64 bytes for screen frame,
  48 bytes for landmark wanted, and 16 bytes for landmark checked.
- Seam sizes are 104 bytes for site start allowed, 48 bytes for typed fields and verify replied,
  40 bytes for typed field, 16 bytes for run stop detail, and 8 bytes for verify timeout set.
- Question kinds are 1..4 with `WORK_QKIND_LANDMARK` = 4; field length is 0..2048 and typed fields are 1..12.
- It depends on `lib/rt/evdecl` only and holds no functions, state, I/O, or allocation.
