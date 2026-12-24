# stepguard library catalog

The `stepguard` library catalog (`EV_SCOPE_LIBRARY`): what `lib/mod/stepguard` says about refused steps. It defines no
kind numbers. Both entries are external and consumed, have no tail and no ranges, so no stored value can break a step.

| Index | Entry | Fixed part |
|---|---|---|
| 0 | `stepguard.many` | 24 bytes |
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
| 20 | `reserved` | u32 | zero |

The kind is the one refused most often in the same ten minutes, of the eight kinds the module holds.

`stepguard.quiet`: ten minutes without a refused step, after a report.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `last_us` | i64 | time of the last refused step |
| 8 | `count` | u32 | refused steps since the last calm time |
| 12 | `reserved` | u32 | zero |

`stepguard.lock` is printed by `python3 -I -B tools/evlock.py --root . write lib/mod/stepguard/catalog`.
