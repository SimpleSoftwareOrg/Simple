# pageline

Standalone driver for the server side of one open WebSocket line per phone (`GET /live`). It uses `lib/drv/webhead` for
request-head and sign-in checks, `lib/fmt/wsframe` for RFC 6455 framing, `lib/fmt/jpull` and `lib/fmt/jw` for JSON v1
messages, `lib/fmt/claims` to read token expiry, and `lib/io/posix_listen` for loopback sockets. It allocates nothing.

## Limits and buffering

- Up to 24 open lines (`PAGELINE_LINES`), at most 4 per person (`PAGELINE_PER_PERSON`); a person's newest line pushes out
  their oldest with close code 4001 (`PAGELINE_CLOSE_TAKEN`: another tab or device of the same person took this place).
  Nothing else begins a close with 4001; a client that closes with a code hears its own code back.
- The server's `hello` carries `me`, up to 16 signs that the application writes for the person (`pageline_asks_ops.signs`).
  Without that function, or when it answers false or writes more, `hello` leaves `me` out.
- `max_lines` defaults to 24 when 0. `lib/drv/rootserve` passes 20 (`LINE_MAX_LINES`), leaving 4 socket slots so extra
  newcomers complete the 101 handshake and close immediately with 1013. When `active_lines >= max_lines`, an extra
  accepted connection completes the 101 handshake and closes immediately with 1013. Because `PLIS_ROOM_CONN` in
  `lib/io/posix_listen` is 24, accepting a 25th simultaneous connection requires raising `PLIS_ROOM_CONN` above 24.
- `wsframe_write_close` rejects 1013, so `pageline_write_close_frame` encodes the 4-byte 1013 close frame directly.
- One shared 8,192-byte head buffer (`head_buf`) and 8,192-byte text copy (`head_text`) serve HTTP upgrades one at a
  time within the 10 s head deadline (per-slot head buffers would cost 192 KiB).
- Each line keeps its own 16,384-byte `in_buf` because `wsframe_reader` unmasks fragments into the caller's message
  buffer; one shared 16 KiB buffer would let a slow or partial frame stall the other 23 lines (cost: 384 KiB).
- Rights are re-checked at the greeting, before each message naming a page, and every 5 s; token expiry (`exp + skew`,
  matching `lib/edge/tokencheck`) closes the line immediately with `over` and 1008. Passkey sessions are not wired here
  because `webhead_person_check` does not expose session expiry.
- A `held` message may carry `"list":N` (1 to 4,294,967,295). It is then answered by one `alive` with `"checked":true,"list":N`,
  after each page of that list has been compared at least once since the message came, and after `gone` and `changed` of what
  was found. A newer `held` takes the place of the older one, which gets no answer of its own. Pages that change meanwhile do
  not begin the comparison anew. Without `list` an `ask` is answered at once, as before: it proves the line, not the pages.
  The longest comparison (24 lines with 12 pages each) ends in the 25th turn. An exchange of the application carries it over.
