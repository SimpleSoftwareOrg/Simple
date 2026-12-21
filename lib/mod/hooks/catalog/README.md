# hooks library catalog

The `hooks` library catalog (`EV_SCOPE_LIBRARY`): the event a public webhook listener emits after it stores one
signed delivery body as a blob. It defines no kind number; a subsystem catalog that lists the entry gives it a kind.
The entry is external and consumed.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `hooks.received` | 48 bytes | none |

The layout matches `sources.hook_received` of `systems/inbox/sources/catalog` byte for byte, so a route copies
bytes without translation.

## hooks.received

Emitted by the webhook listener driver; consumed by the inbox source module.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `blob_hash` | u8[32] | SHA-256 of the stored raw body |
| 32 | `arrived_utc` | i64, 0..INT64_MAX | arrival time in UTC seconds |
| 40 | `byte_count` | u32, 0..1,048,576 | body length |
| 44 | `product` | u8, 1..2 | 1 page, 2 Instagram |
| 45 | `reserved` | u8[3] | zero |

`hooks.lock` holds the entry hash and the range lines, produced by
`python3 -I -B tools/evlock.py write lib/mod/hooks/catalog > lib/mod/hooks/catalog/hooks.lock`.
`tests/` has the lock test, the row test and the payload test.
