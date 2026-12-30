# stepguard library catalog

The `stepguard` library catalog (`EV_SCOPE_LIBRARY`): what `lib/mod/stepguard` says about refused steps. It defines no
kind numbers. Both entries are external and consumed and have no tail. Only `system` and the spare fields have a range, and the module
sets them itself, so no stored value can break a step.

| Index | Entry | Fixed part |
|---|---|---|
| 0 | `stepguard.many` | 32 bytes |
| 1 | `stepguard.quiet` | 16 bytes |

`stepguard.many`: many steps were refused in ten minutes.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `since_us` | i64 | time of the first refused step in the window, `INT64_MIN` when unknown |
| 8 | `count` | u32 | refused steps in the window |
| 12 | `reason` | u16 | `ev_refusal` of the latest refused step of the kind refused most often |
| 14 | `module` | u16 | number of the instance that broke the step, `EV_NO_INSTANCE` when none is named |
| 16 | `kind` | u16 | kind it was handling |
| 18 | `emit_kind` | u16 | kind it wanted to emit, `EV_NO_KIND` when none is named |
| 20 | `of_kind` | u32 | how many of the `count` refused steps are of this kind |
| 24 | `system` | u16, 0 to 16 | number of the system that is watched, from 1; 0 is not told |
| 26 | `spare_code` | u16, 0 | |
| 28 | `spare` | u32, 0 | |

The kind is the one refused most often in the same ten minutes, of the eight kinds the module holds. When three kinds
are refused once each, `count` is 3 and `of_kind` is 1: read "3 refused, 1 of them of this kind".

`module` is a place in a table and may change between two builds. **No cause key is made of it**, or the same fault opens
a second time after a release.

`stepguard.quiet`: ten minutes without a refused step, after a report.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `last_us` | i64 | time of the last refused step |
| 8 | `count` | u32 | refused steps since the last calm time |
| 12 | `system` | u16, 0 to 16 | as in `many` |
| 14 | `spare_code` | u16, 0 | |

Several systems can report into one kind of a system that collects. A `quiet` ends only the alarm of its own `system`.

A spare field is a plain field with the range 0 to 0: its range can grow and give it a meaning, its name and place stay.

`stepguard.lock` is printed by `python3 -I -B tools/evlock.py --root . write lib/mod/stepguard/catalog`.
