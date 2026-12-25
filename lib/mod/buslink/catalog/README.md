# buslink library catalog

The `buslink` library catalog (`EV_SCOPE_LIBRARY`): events that come from the event list of another machine. It defines no kind
numbers. All entries are external.

| Index | Entry | Fixed part | Tail | Use |
|---|---|---|---|---|
| 0 | `buslink.arrived` | 48 bytes | up to 65,448 bytes | consumed, an input |
| 1 | `buslink.hole` | 32 bytes | none | recorded only |
| 2 | `buslink.refused` | 32 bytes | none | consumed |
| 3 | `buslink.peer` | 16 bytes | none | consumed, an input |

`buslink.arrived`: an event of a system there. The tail is its payload as it was stored there.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `list` | u32 | the event list it was stored in |
| 4 | `system` | u16 | its system in that list |
| 6 | `kind` | u16 | its kind there |
| 8 | `seq` | u64 | its number there |
| 16 | `before` | u64 | the number of the event sent before it on this way, 0 for the first |
| 24 | `writer` | u32 | the number of the writer that wrote it, not of the one that sends it now |
| 28 | `bytes` | u32, 0 to 65,448 | length of the tail |
| 32 | `time_us` | i64 | its time there |
| 40 | `cluster` | u32 | the number of the cluster, from the same `rt.writer` as `writer`; 0 when that list has no numbers of writers |
| 44 | `spare` | u32, 0 to 0 | |

`cluster`, `list`, `writer`, `system` and `seq` are the full name of an event. It stays the same when another machine becomes the
writer. A list that is begun again by hand gets a new cluster number and can give the same `seq` to another event: then only
`cluster` surely tells the two apart.

`buslink.hole`: an event is missing on a way.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `list`, `system` | u32, u16 | the way |
| 6 | `spare` | u16, 0 to 0 | |
| 8 | `last` | u64 | the last number that is here |
| 16 | `before`, `seq` | u64, u64 | of the event that came too early |

`buslink.refused`: an event was not given on.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `list`, `system`, `kind`, `seq`, `writer`, `bytes` | u32, u16, u16, u64, u32, u32 | as in `arrived` |
| 24 | `reason` | u8, 1 to 255 | 1 no row, 2 wrong length, 3 no place for the way, 4 no open slot has the kind of the row |
| 25 | `spare_bytes` | 3 bytes, 0 to 0 | |
| 28 | `spare` | u32, 0 to 0 | |

`buslink.peer`: another list is reached or lost.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `list` | u32 | the list |
| 4 | `state` | u8, 1 to 255 | 1 reachable, 2 lost |
| 5 | `spare_byte` | u8, 0 to 0 | |
| 6 | `spare` | u16, 0 to 0 | |
| 8 | `since_us` | i64 | since when |

New codes may come: a reader shows an unknown one as not known, never as good.

The spare fields are plain fields that take only 0 today. A later version can widen their range and give them a meaning; their
place and type stay.

## The ways (`buslink_ways.h`, target `:ways`)

Plain functions on the state of `buslink.take`. They lie here so that a driver can use them too.

- `buslink_last` is the last number stored for a way, 0 when there is none.
- `buslink_judge` says what the module does with an event; `buslink_ways_on_arrived` is the fold.
- `buslink_table_check` looks at the table of every `buslink.take` of an application and returns the first fault with its system
  and row: no table, numbers in a new table, a row half empty or twice, a kind that is not the first one bound to an open
  slot, other sizes than its entry, a largest event above 65,448 bytes, more than 32 ways.

`buslink.lock` is printed by `python3 -I -B tools/evlock.py --root . write lib/mod/buslink/catalog`.
