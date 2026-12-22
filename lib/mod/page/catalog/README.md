# page library catalog

The `page` library catalog (`EV_SCOPE_LIBRARY`): the events between the driver of a signed-in page and the system that decides
its actions. It names no system and defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Both entries are
external and consumed. The fixed parts are the structs of `page_catalog.h`. Nothing emits or consumes them yet.

| Index | Entry | Fixed part | Tail (most) | Who sends it |
|---|---|---|---|---|
| 0 | `page.asked` | 24 bytes | text, 49,407: the e-mail, then the JSON text | the page driver, when a signed-in person sends an action |
| 1 | `page.answered` | 24 bytes | text, 512: one plain sentence | the system's deciding module, once for every `page.asked` |

What the driver has checked before it sends `page.asked` (sign-in, origin, length) is described in `lib/drv/webhead`. This catalog
carries only the result, the e-mail. No token, no address of a request and no byte of a file is ever in an event.

`starts` is the start count in which the request was made; both sides ignore another start. `conn` is the request inside that start and
is never used again. The answer repeats both.

## page.asked

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | the start count |
| 8 | `conn` | u64, 1..9,223,372,036,854,775,807 | the request |
| 16 | `email_bytes` | u16, 1..255 | tail part: the verified e-mail |
| 18 | `text_bytes` | u16, 2..49,152 | tail part: the JSON text as it came; the catalog does not check that it is JSON |
| 20 | `route` | u8, 1..1 | `PAGE_ROUTE_ACTION` 1, an action |
| 21 | `reserved` | u8[3] | zero |

The largest payload is 49,431 bytes. With the 32 bytes the event head takes that is 49,463 of the 65,536 an event may have.

## page.answered

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | copied from the request |
| 8 | `conn` | u64, 1..9,223,372,036,854,775,807 | copied from the request |
| 16 | `number` | u32 | the number of what was done, for an Undo; 0 for none |
| 20 | `status` | u16, 200..599 | the HTTP status |
| 22 | `text_bytes` | u16, 0..512 | tail part: the sentence, UTF-8, not JSON; the driver escapes it |

The largest payload is 536 bytes.

The lock is produced by `python3 -I -B tools/evlock.py write lib/mod/page/catalog`.

## Tests

`page_lock_test` (the lock against the catalog), `page_rows_test` (order, every offset, size and bound by value), `page_payload_test`
(every bound at its edge and one past it, exact lengths, the largest payloads).
