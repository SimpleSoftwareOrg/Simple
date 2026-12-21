# lib/fmt/httpresp

Incremental pull parser for HTTP/1.1 responses. It parses one response from caller-provided byte slices.
The parser is a fixed-size caller-owned struct with no allocation, no I/O, no clock and no recursion.
Each call to `http_parser_next` consumes bytes until one event is ready and advances the input slice.
`http_parser_eof` ends the stream and accepts a read-until-close body or refuses a truncated message.

## Limits

- Version: `HTTP/1.0` or `HTTP/1.1`; status code `200..599`.
- Status, header, trailer and chunk-size lines are at most `HTTP_MAX_LINE` = 8192 bytes, excluding CRLF.
- Header and trailer lines together are at most `HTTP_MAX_HEADERS` = 100 per message.
- Line endings are strict CRLF everywhere.
- Header names are tokens, lower-cased in events; values are trimmed of leading and trailing SP/HTAB.
- Obsolete folding, LF without CR and CR without LF are refused.
- `Content-Length`: ASCII digits only, value at most `UINT64_MAX`, and at most one Content-Length line.
- `Transfer-Encoding`: exactly `chunked`, case-insensitive; at most one TE line; not in HTTP/1.0.
- TE and Content-Length together are refused in either order.
- Status 204 and 304 accept only Content-Length 0 or no framing and have no body.
- Chunk size lines are 1 or more hex digits with value at most `UINT64_MAX`; extensions reject control bytes except HTAB and 0x7F.
- Body bytes are never buffered; each BODY slice points into the caller's input and never spans a chunk boundary.
- Bytes after END are refused with `HTTP_E_EXTRA`.

## Framing kinds

- `HTTP_FRAMING_NONE`: 204 and 304, no body.
- `HTTP_FRAMING_LENGTH`: Content-Length body, possibly zero.
- `HTTP_FRAMING_CHUNKED`: chunked body with optional extensions and trailers, ended by the blank line after trailers.
- `HTTP_FRAMING_CLOSE`: read until the stream ends, ended only by `http_parser_eof`.

## Failure statuses

Every parser refusal after the first is sticky: later calls return the same code, consume nothing and yield no event.
`HTTP_E_ARG` for a null pointer or null input pointer with non-zero length is not sticky.

- `HTTP_E_STATUS_LINE`: malformed status line or status outside 200..599.
- `HTTP_E_HEADER`: malformed header or trailer line.
- `HTTP_E_FOLDING`: header or trailer line starts with SP or HTAB.
- `HTTP_E_LINE_ENDING`: LF without CR, or CR without LF.
- `HTTP_E_LINE_TOO_LONG`: line longer than `HTTP_MAX_LINE`.
- `HTTP_E_TOO_MANY_HEADERS`: more than `HTTP_MAX_HEADERS` header and trailer lines.
- `HTTP_E_CONTENT_LENGTH`: bad value, overflow, or a second Content-Length line.
- `HTTP_E_FRAMING`: invalid Transfer-Encoding, TE with HTTP/1.0, TE with Content-Length, or framing on 204/304 or in a trailer.
- `HTTP_E_CHUNK`: bad chunk-size line, size overflow, or missing CRLF after chunk data.
- `HTTP_E_EXTRA`: bytes after the end of the message.
- `HTTP_E_TRUNCATED`: stream ended before the message was complete.

## Tests

The thirteen test targets cover status lines, headers, framing, limits, syntax, chunk and trailer refusals,
split and byte-wise feeding, streaming bodies, complexity and character and slice edges:
`parse_basic_test`, `parse_count_test`, `parse_framing_test`, `parse_limits_test`, `parse_reject_chunk_test`,
`parse_reject_framing_test`, `parse_reject_syntax_test`, `parse_split_test`, `parse_stream_test`,
`complexity_test`, `survivor_chars_test`, `survivor_edges_test`, `survivor_head_test`.

## Fuzz targets

- `httpresp_whole_fuzz`: feeds each input as one response slice, then EOF. It checks that the parser stays inside
  the input, reaches a final status within `input length + 3` calls, reports at most input-length body bytes,
  and reports exactly Content-Length body bytes when it completes.
- `httpresp_split_fuzz`: the first byte chooses the number of split pieces (0..16), the next two bytes per piece
  are a little-endian piece length, and the remaining bytes are the response. It checks that event kinds, status
  fields, header and trailer names and values, concatenated body bytes and the final status equal a whole parse.
