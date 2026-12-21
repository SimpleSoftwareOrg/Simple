# outcall library catalog

The `outcall` library catalog (`EV_SCOPE_LIBRARY`): the events of a call to an outside service, from a subsystem
wanting a call to the result handed back. It defines no kind numbers; a subsystem catalog that lists an entry gives
it a kind. Every entry is external and consumed. The fixed parts and the tails below are the structs of
`outcall_catalog.h`. A credential appears only as a template in the request tail, never as a value.

The ten entries of `plan/wave5/host.md` section 3.8 and the two appended pairs below.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `outcall.want` | 72 bytes | none |
| 1 | `outcall.go` | 96 bytes | none |
| 2 | `outcall.result` | 72 bytes | none |
| 3 | `outcall.done` | 72 bytes | none |
| 4 | `outcall.request` | 64 bytes | text, 65,440 |
| 5 | `outcall.answered` | 104 bytes | text, 65,400 |
| 6 | `outcall.request_blobs` | 224 bytes | text, 65,280 (four body parts or one path segment and body parts) |
| 7 | `outcall.answered_blobs` | 104 bytes | text, 65,400 |
| 8 | `outcall.request_headers` | 80 bytes | text, 65,424 |
| 9 | `outcall.answered_headers` | 104 bytes | text, 65,400 |

`arg` is 56 bytes and `done_arg` 48. A budget of 0 is the driver's 10,000 ms. `deadline_us` and `start_by_us` are
data (times the call must meet), not the time of their record.

## Outcomes

`OK` 0, `REFUSED` 1, `UNREACHABLE` 2, `TIMEOUT` 3, `BAD_ANSWER` 4, `TOO_LARGE` 5, `UNAUTHORIZED` 6, `LIMITED` 7,
`NOT_CONFIGURED` 8, `UNKNOWN` 9 (in flight at a restart, or delivered again), `LOST` 10 (no result by `deadline_us`
plus 15 s); `OUTCALL_OUTCOME_*` in the header. The driver's own outcome in `outcall.answered` is 0 to 9 (`https_outcome`).

## outcall.want

Emitted by the service's sync module; consumed by `outcall.queue`. A subsystem wants a call.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `service` | u16 | service |
| 6 | `operation` | u16 | operation |
| 8 | `budget_ms` | u32, 0..15,000 | time budget, 0 for the driver's default |
| 12 | `attempts_max` | u8, 1..8 | attempts allowed |
| 13 | `reserved` | u8[3] | zero |
| 16 | `arg` | u8[56] | argument bytes |

No tail.

## outcall.go

Emitted by `outcall.queue`; consumed by the service's codec module. The call goes out.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `start_by_us` | i64 | latest start |
| 16 | `deadline_us` | i64 | deadline |
| 24 | `call` | u32 | call number |
| 28 | `service` | u16 | service |
| 30 | `operation` | u16 | operation |
| 32 | `budget_ms` | u32, 0..15,000 | time budget |
| 36 | `attempt` | u8, 1..8 | this attempt |
| 37 | `reserved` | u8[3] | zero |
| 40 | `arg` | u8[56] | argument bytes |

No tail.

## outcall.result

Emitted by the codec module; consumed by `outcall.queue`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 8 | `retry_after_s` | u32 | as received |
| 12 | `commands` | u32 | commands the codec read |
| 16 | `http_status` | u16, 0..599 | status |
| 18 | `outcome` | u8, 0..10 | outcome |
| 19 | `exchanged` | u8, 0..1 | 0 when no request byte left the host |
| 20 | `reserved` | u8[4] | zero |
| 24 | `done_arg` | u8[48] | result bytes for the sync module |

No tail.

## outcall.done

Emitted by `outcall.queue`; consumed by the sync module. The result with its outcome.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | u32 | call number |
| 4 | `service` | u16 | service |
| 6 | `operation` | u16 | operation |
| 8 | `retry_after_s` | u32, 0..3,600 | capped by the queue |
| 12 | `commands` | u32 | commands |
| 16 | `http_status` | u16, 0..599 | status |
| 18 | `outcome` | u8, 0..10 | outcome |
| 19 | `attempts` | u8, 0..8 | attempts made |
| 20 | `reserved` | u32 | zero |
| 24 | `done_arg` | u8[48] | result bytes |

No tail.

## outcall.request

Emitted by the codec module; consumed by the HTTPS driver (outlet). Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start count |
| 8 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 16 | `start_by_us` | i64 | latest start |
| 24 | `deadline_us` | i64 | deadline |
| 32 | `budget_ms` | u32, 0..15,000 | time budget |
| 36 | `answer_max` | u32, 0..1,048,576 | most answer bytes |
| 40 | `method_bytes` | u16, 1..16 | tail part 1 |
| 42 | `host_bytes` | u16, 1..253 | tail part 2 |
| 44 | `path_bytes` | u16 | tail part 3: path template |
| 46 | `type_bytes` | u16 | tail part 4: content type |
| 48 | `auth_bytes` | u16 | tail part 5: authorization template |
| 50 | `capture_bytes` | u16 | tail part 6: capture rules |
| 52 | `body_bytes` | u32 | tail part 7: body template |
| 56 | `to_blob` | u8, 0..1 | store the body as a blob |
| 57 | `reserved` | u8[7] | zero |

Tail: method, host, path, type, auth, capture, body in that order, at most 65,440 bytes.

## outcall.answered

Emitted by the HTTPS driver (input); consumed by the codec module. Crosses a border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `go_seq` | u64 | `seq` of the `outcall.go` served |
| 8 | `retry_after_s` | u32 | as received |
| 12 | `body_bytes` | u32, 0..65,400 | tail part 1: the body, only without capture rules |
| 16 | `captured` | u32, 0..4 | secret values stored |
| 20 | `status` | u16, 0..599 | status |
| 22 | `outcome` | u8, 0..9 | the driver's outcome |
| 23 | `in_blob` | u8, 0..1 | body stored as a blob |
| 24 | `exchanged` | u8, 0..1 | 0 when no request byte left the host |
| 25 | `plain_count` | u8, 0..4 | plain rules of the request |
| 26 | `plain_state` | u8[4], each 0..3 | 0 absent, 1 given, 2 cut, 3 refused |
| 30 | `plain_bytes_1` | u16, 0..256 | tail part 2 |
| 32 | `plain_bytes_2` | u16, 0..256 | tail part 3 |
| 34 | `plain_bytes_3` | u16, 0..256 | tail part 4 |
| 36 | `plain_bytes_4` | u16, 0..256 | tail part 5 |
| 38 | `reserved` | u8[2] | zero |
| 40 | `plain_number` | u64[4] | plain number values |
| 72 | `blob_hash` | u8[32] | hash of the stored blob |

Tail: the body, then the plain texts, at most 65,400 bytes; never both.

## outcall.request_blobs

Appended entry for requests whose body takes up to 4 parts from the blob store, so personal data or large screenshots
never enter the event log. Existing `outcall.request` and `outcall.answered` stay unchanged. The lawful extension
for a blob path segment is a widened range on the existing `blob_encoding` field: its values stay 0..4, the layout
hash and entry index are unchanged, and old records with encodings 0..3 replay the same.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts`..`to_blob` | (as `outcall.request`) | offsets 0..56 match `outcall.request` |
| 57 | `blob_count` | u8, 0..4 | number of active blob parts |
| 58 | `blob_encoding` | u8[4], each 0..4 | 1 `json_string`, 2 `base64`, 3 `urlencoded`, 4 one path segment; 0 for unused slots |
| 62 | `reserved` | u8[2] | zero |
| 64 | `blob_bytes` | u32[4], 0..1,048,576 | expected raw length of each blob; 1..128 for a path segment |
| 80 | `blob_place` | u32[4], 0..65,280 | body offset in the body tail slice; path offset in the path tail slice |
| 96 | `blob_hash` | u8[128] | four 32-byte SHA-256 hashes laid end to end |

Tail: method, host, path, type, auth, capture, body in that order, at most 65,280 bytes. A codec splits its body
template into `blob_count + 1` self-contained `cred` templates placed end to end in the body slice, recording the end
offset of each template chunk in `blob_place`. At most one active part may have encoding 4; its `blob_place` splits
the path template into a prefix and a suffix, each a self-contained `cred` template, with the validated blob segment
inserted between their filled forms. A path segment is 1 to 128 bytes of letters, digits, `-`, `.`, `_` or `~`, and
is neither `.` nor `..`. Body parts keep non-decreasing `blob_place` values; each unused slot must be all zero.
`outcall.request_headers` carries no blob parts and stays unchanged.

## outcall.answered_blobs

Appended answer entry for `outcall.request_blobs`. Same 104-byte fixed layout and 65,400-byte tail limit as
`outcall.answered`, except `outcome` is bounded `0..10` so `10` (`HTTPS_BAD_BLOB`) refuses a missing, corrupt,
mismatched, invalid UTF-8, or oversized blob body before any byte is sent.

## outcall.request_headers

Appended entry for requests carrying 0 to 4 extra headers beside the fixed request fields. The fixed prefix at
offsets 0..56 matches `outcall.request`. Existing `outcall.request`, `outcall.request_blobs` and their answers stay
unchanged.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts`..`to_blob` | (as `outcall.request`) | offsets 0..56 match `outcall.request` |
| 57 | `header_count` | u8, 0..4 | number of active extra headers |
| 58 | `header_secret` | u8[4], each 0..1 | 0 literal value, 1 credential template |
| 62 | `header_name_bytes_1` | u8, 0..40 | tail part 8: name of header 1 |
| 63 | `header_name_bytes_2` | u8, 0..40 | tail part 9: name of header 2 |
| 64 | `header_name_bytes_3` | u8, 0..40 | tail part 10: name of header 3 |
| 65 | `header_name_bytes_4` | u8, 0..40 | tail part 11: name of header 4 |
| 66 | `header_value_bytes_1` | u16, 0..256 | tail part 12: value or template of header 1 |
| 68 | `header_value_bytes_2` | u16, 0..256 | tail part 13: value or template of header 2 |
| 70 | `header_value_bytes_3` | u16, 0..256 | tail part 14: value or template of header 3 |
| 72 | `header_value_bytes_4` | u16, 0..256 | tail part 15: value or template of header 4 |
| 74 | `reserved` | u8[6] | zero |

Tail: method, host, path, type, auth, capture, body, then the four header names 1..4, then the four header values
1..4, at most 65,424 bytes. A codec puts the same construction as `outcall.request` in the first seven parts, then
adds each extra header in slot order. For a literal header (flag 0) the value bytes are the literal value, at most 128
bytes of 0x20..0x7E. For a secret header (flag 1) the value bytes are one `cred` template (the same wire form as the
authorization template and no second secret syntax), at most 256 bytes; the HTTPS driver expands it for the request's
host and requires the expanded bytes to be 0x20..0x7E and at most 128 bytes before sending. Names are 1..40 bytes of
letters, digits and hyphen, never a denied name; every active slot must be distinct and every unused slot all zero.
The HTTPS driver rejects a bad slot with its own outcome `11` (`HTTPS_BAD_HEADER`) before any byte is sent.

## outcall.answered_headers

Appended answer entry for `outcall.request_headers`. Same 104-byte fixed layout and 65,400-byte tail limit as
`outcall.answered`, except `outcome` is bounded `0..11` so `11` (`HTTPS_BAD_HEADER`) refuses a bad name, denied or
duplicate name, bad literal value, bad template, or an expanded secret with a control byte or above 128 bytes before
any byte is sent.
