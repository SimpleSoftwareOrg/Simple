# desk shared club_request

The one place that writes a request to the club's MCP tool, and the only one that handles the name of the club's key.
`systems/desk/work/club_calls` (claim, report, renew) and `systems/desk/work/content_bind` (blob) give their own arguments; everything else is written here.

- `club_request_build` writes the JSON-RPC call (`tools/call`, tool `posting`), the path, the authorization template and the three plain headers
  into the caller's room, then the fixed part and the tail of `outcall.request_headers`.
- The authorization is a `lib/fmt/cred` template with the NAME of the secret (default `DESK_CLUB_TOKEN`). The value is never here: the HTTPS driver puts it in.
- A path (default `/mcp`) starts with `/`, has 1 to 64 bytes and only bytes that a URL may hold. A secret name has 1 to 64 bytes of `A-Z a-z 0-9 _ - .`.
- Outcome `not configured` for a bad path or name, `refused` for a call that does not fit its room or its tail. Then nothing is written into the fixed part, and
  the tail has no bytes. An outcome is a number; no text of the request is quoted anywhere.
- The caller's room is `2 * json_most + CLUB_REQUEST_EXTRA_BYTES`. The caller checks its size, the host and the state before it asks.
- No allocation, no writable static data, no I/O, no state.

Tests: `tests/club_request_test.c`; the bytes of each kind of call are pinned in the tests of the two modules that ask.
