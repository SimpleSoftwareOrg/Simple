# upload library catalog

The `upload` library catalog (`EV_SCOPE_LIBRARY`): the events between the module that decides about photos and videos and
the HTTP handler of `/media`. It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every
entry is external and consumed. The fixed parts are the structs of `upload_catalog.h`. Bytes of a file are never in an
event, only sizes, types and hashes. Nothing emits or consumes these entries yet.

| Index | Entry | Fixed part | Tail (most) | Direction |
|---|---|---|---|---|
| 0 | `upload.asked` | 40 bytes | text, 255 | handler to module |
| 1 | `upload.part_put` | 32 bytes | none | handler to module |
| 2 | `upload.finished` | 64 bytes | records of 32, 2,048 | handler to module |
| 3 | `upload.answer` | 40 bytes | none | module to handler |
| 4 | `upload.serve` | 32 bytes | records of 32, 2,048 | module to handler |
| 5 | `upload.sent` | 32 bytes | none | handler to module |
| 6 | `upload.revoked` | 16 bytes | none | module to handler |
| 7 | `upload.sweep` | 8 bytes | none | module to handler |
| 8 | `upload.article_asked` | 32 bytes | text, 255 | handler to module |

Every entry starts with `starts` (u64 at 0, the start count in which it was made; both sides ignore another start) and
`conn` (u64 at 8, the request it belongs to; a number is never used again), only `upload.sweep` has no `conn`. `reserved` bytes are zero.

Codes, one name per value in the header: `UPLOAD_ASK_*` (the route asked for), `UPLOAD_KIND_*`, `UPLOAD_SCOPE_*` (who may
see an item), `UPLOAD_PUT_*` (what became of a part or an upload), `UPLOAD_TYPE_*` (1..5 are those of
`lib/drv/media`, 6 is the markdown of an export), `UPLOAD_STORE_*` (uploads or exports), `UPLOAD_SENT_*`.

## upload.asked

A request that passed the head check, with the verified email. Opening and finishing an upload ask, and the first request
for a file; parts and later requests under a permit do not.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | size of the file (open) or of the part |
| 24 | `number` | u32 | the upload, the item or the export (they are numbered apart; `route` says which), 0 for an open |
| 28 | `case_id` | u32 | the case, 0 for none |
| 32 | `email_bytes` | u16, 1..255 | tail part: the email |
| 34 | `route` | u8, 1..6 | open, part, done, get an item to look at, get an export, get an item as a file to keep |
| 35 | `kind` | u8, 0..2 | none, image, video |
| 36 | `scope` | u8, 0..3 | none, staff, owners, case |
| 37 | `part` | u8, 0..63 | the part |
| 38 | `reserved` | u8[2] | zero |

## upload.article_asked

Asks to open an upload for a know-how article, with the verified email. Nothing sends it yet. It has no scope: the module decides from the
article itself who may see the file. It is an entry of its own so that an article's number is never read as a case's. Finishing the upload and
opening the file go through `upload.asked`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | size of the file |
| 24 | `article` | u32, 1.. | the article |
| 28 | `email_bytes` | u16, 1..255 | tail part: the email |
| 30 | `kind` | u8, 1..2 | image, video |
| 31 | `reserved` | u8 | zero |

## upload.part_put

Not used for now: parts are the handler's own business until the upload is finished.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `upload` | u32, 1.. | the upload |
| 20 | `bytes` | u32, 0..1,048,576 | bytes stored |
| 24 | `outcome` | u8, 0..7 | ok, incomplete, refused, full, no room, disk, busy, cut |
| 25 | `part` | u8, 0..63 | the part |
| 26 | `type` | u8, 0..7 | the sniffed type; 6 (an export) is never sniffed |
| 27 | `reserved` | u8[5] | zero |

## upload.finished

Sent after every part is durable under its hash.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | length of the file |
| 24 | `upload` | u32, 1.. | the upload |
| 28 | `outcome` | u8, 0..7 | as above |
| 29 | `parts` | u8, 0..64 | tail part: the SHA-256 of every part, in order |
| 30 | `type` | u8, 0..7 | the sniffed type; 6 (an export) is never sniffed |
| 31 | `reserved` | u8 | zero |
| 32 | `hash` | u8[32] | SHA-256 of the file |

## upload.answer

The answer to a request that gets no file. A "no" to a download is a 404, whatever the reason.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | size admitted |
| 24 | `upload` | u32 | the upload opened |
| 28 | `media` | u32 | the item recorded |
| 32 | `status` | u16, 200..599 | the HTTP status |
| 34 | `parts` | u8, 0..64 | parts expected |
| 35 | `reserved` | u8[5] | zero |

## upload.serve

A permit: the email that asked may read this file for at most 10 minutes. The audit record is written in the same step. The handler builds the download name from
the number and the type alone (`media-123.jpg`, `export-123.md`).

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | length of the file |
| 24 | `media` | u32, 1.. | the item, or the export when `store` is exports |
| 28 | `type` | u8, 1..7 | the type sent |
| 29 | `store` | u8, 1..2 | uploads or exports |
| 30 | `parts` | u8, 1..64 | tail part: the SHA-256 of every part, in order |
| 31 | `reserved` | u8 | zero |

## upload.sent

Exactly one for every `upload.serve`, when the permit ends, with all bytes sent under it.

| Offset | Field | Type | Role |
|---|---|---|---|
| 16 | `bytes` | u64 | bytes sent |
| 24 | `media` | u32, 1.. | as in `upload.serve` |
| 28 | `outcome` | u8, 0..2 | whole, cut off, a part was missing |
| 29 | `reserved` | u8[3] | zero |

## upload.revoked

Ends the permit that the request `conn` got, and every answer running under it. Nothing beyond `starts` and `conn`.

## upload.sweep

Sent after something with files was erased: the handler walks the stored uploads and removes those whose content only erased
items have. It does the same once at every start, so there is no answer. Nothing beyond `starts`.
