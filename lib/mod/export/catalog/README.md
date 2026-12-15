# export library catalog

The `export` library catalog (`EV_SCOPE_LIBRARY`): the events between a module that keeps exports and the export driver
(`lib/drv/exports`). It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every entry
is external and consumed. The fixed parts are the structs of `export_catalog.h`. No entry has a tail: the text of an
export is never in an event.

| Index | Entry | Fixed part | Direction |
|---|---|---|---|
| 0 | `export.write` | 24 bytes | module to driver |
| 1 | `export.written` | 56 bytes | driver to module |
| 2 | `export.drop` | 40 bytes | module to driver |

`starts` is the start count in which the request was made. Both sides ignore an event of another start.

## export.write

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `stream` | u64 | the module's number for this export |
| 16 | `case_id` | u32, 1.. | the case |
| 20 | `editor` | u32 | the person who asked, for the export's content |

## export.written

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `stream` | u64 | the export answered |
| 16 | `bytes` | u32, 0..1,048,576 | length of the file, 0 on a failure |
| 20 | `outcome` | u8, 0..5 | 0 ok, 1 no such case, 2 too big, 3 store full, 4 no room on the disk, 5 disk |
| 21 | `reserved` | u8[3] | zero |
| 24 | `hash` | u8[32] | SHA-256 of the file, zero on a failure |

## export.drop

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `hash` | u8[32] | the file to remove |
