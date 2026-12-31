# lib/fmt/wsframe: server-side RFC 6455 (version 13) WebSocket framing

Pure server-side WebSocket handshake, frame reader and frame writer with no sockets, clock, allocation or global state.
All memory is owned by the caller; `sizeof(wsframe_reader)` (which includes the 125-byte control-frame buffer and
excludes the caller's message buffer) is strictly below 256 bytes and checked at compile time and in tests.

## SHA-1 and Base64

SHA-1 lives privately in `src/wsframe_sha1.c` and is for the RFC 6455 opening handshake only; it provides no
cryptographic protection.

Base64 encoding and key validation also live privately in `src/wsframe_handshake.c`. `cred_base64` in `lib/fmt/cred`
is not reused because it is declared in private `lib/fmt/cred/src/cred_internal.h` (not in `cred.h`), does not
validate incoming base64 keys, and `lib/fmt/cred` pulls in `lib/fmt/hmac` (mbedTLS).

## Handshake

`wsframe_handshake` validates `Upgrade` (HTTP token list containing `websocket`, ASCII case-insensitive), `Connection`
(HTTP token list containing `Upgrade`, ASCII case-insensitive), `Sec-WebSocket-Version` (`13`), `Sec-WebSocket-Key`
(canonical standard base64 of exactly 16 bytes with zero trailing padding bits), and `Origin` (non-empty exact byte
match against non-empty `allowed_origin`, matching `lib/drv/webhead`). Leading and trailing ASCII SP/HTAB are trimmed on
incoming header values. It writes the exact 129-byte `HTTP/1.1 101 Switching Protocols` reply with no
`Sec-WebSocket-Extensions` and no `Sec-WebSocket-Protocol` headers.

## Reader and Writer

`wsframe_read` accepts input in pieces of any size (including one byte at a time), unmasks payload bytes in place as
they land in the caller's message buffer (or the reader's 125-byte control buffer), and emits whole text messages,
pings, pongs, and closes (with optional code and UTF-8 reason). Control frames interleaved between fragments of a text
message are emitted immediately without disturbing the message buffer. UTF-8 is validated over the whole message (and
close reason) with `lib/fmt/jutf8`. After an error or a close, nothing more is consumed or emitted.

Refusals return `WSFRAME_READ_ERROR` with `event.close_code` set to:
- `1002`: unmasked frame, reserved bits set, unknown opcode, fragmented control frame, control frame over 125 bytes,
  non-minimal length encoding, MSB set in 64-bit length, continuation without start, data frame inside a fragmented
  message, close length 1, or close code outside RFC 6455 (`1000..1003`, `1007..1011`, `3000..4999`).
- `1003`: binary frame.
- `1007`: invalid UTF-8 in a text message or close reason.
- `1009`: text message exceeding `message_cap` (decided from the decoded length before any payload byte is kept).

The `event.payload` slice points into the caller's message buffer (text) or the reader (ping, pong, close reason) and
stays valid until the next call to `wsframe_read` or `wsframe_reader_init`.

`wsframe_write_text_head`, `wsframe_write_ping`, `wsframe_write_pong`, and `wsframe_write_close` emit unmasked server
frames and return `0` on invalid arguments, invalid close code/reason, or insufficient output space.

## What a driver must handle

The caller or driver handles TCP/TLS sockets, HTTP request head reading (for example `lib/drv/webhead`), method/target/
`Host`/duplicate-header checks, rejecting unwanted headers, reading the `101` write completion, sending a close frame on
`WSFRAME_READ_ERROR`, answering pings with pongs, writing text payload bytes after `wsframe_write_text_head`, timeouts,
and closing the connection.
