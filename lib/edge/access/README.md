# lib/edge/access

The edge's access step: raw request bytes in, one `http.refused` or one `http.received` event out. It decides
framing, the clock, the token and the origin in today's order with today's answers, and fails closed. Pure: the clock
and the stores come in through the configuration and the frame, no I/O, no allocation, no recursion, no VLA, no
writable static data. It never writes an answer: the step `http.route` answers from the event.

Contract: `plan/wave5/host.md` section 4.5 (whole), the `lib/edge/access` row of section 2, D11, D25, D28, D37, 3.1,
3.4, 3.7, 1.1 and 8; rulings U1 to U4, T1 and Z1 of `plan/wave5/rulings.md`. `access.h` grew from the section's block
by the local credential table and `edge_access_config.local`, and by `edge_access_config.door` with `edge_access_ready` (both below).

Dependencies: `lib/fmt/httpsrv` (framing), `lib/fmt/httproute` (origin, endpoint match, verb), `lib/edge/tokencheck`
(the token), `lib/fmt/claims` (the unchecked claim of log mode), `lib/view/caller` (`caller_admit`, which decides what
a forged token is), `lib/edge/sessioncheck` (the session of our own pages), and the catalogs `lib/mod/http`, `lib/mod/endpoints`, `lib/mod/signin`.

Parts: `src/access_frame.c` (arguments, work memory, framing), `src/access_decide.c` (clock, token, origin, endpoint,
claim), `src/access_door.c` (sessions), `src/access_write.c` (the two events and the failure event).

## `edge_access_frame(config, frame, conn, out)`

The first row that holds decides. "Written" is the event left in `out->event[0 .. out->len)`.

| # | Condition | Result | Reason | Status | Written |
|---|---|---|---|---|---|
| 0a | `out` or `out->event` NULL | `EDGE_REFUSED` | | | nothing; the frame is wiped when it can be |
| 0b | `config` NULL or not ready (`edge_access_ready`, below); `frame` or `frame->bytes` NULL; `frame->capacity` 0; `frame->len > frame->capacity`; `out->capacity` below 38,959 | `EDGE_REFUSED` | 1 frame | 500 | the failure event (below) |
| 1 | `httpsrv_parse` (body limit 61,440) needs more bytes, `len < capacity` and not `peer_done` | `EDGE_NEED_MORE` | | | nothing (`out->len` 0); the frame is left as it was |
| 2a | `httpsrv_parse` refuses the bytes | `EDGE_REFUSED` | 1 frame | 400, 411, 413, 431, 501, 505 as `httpsrv_status_of` maps it; 500 for any other | `http.refused`, block zero |
| 2b | more bytes needed and `len == capacity` | `EDGE_REFUSED` | 1 frame | 413 | `http.refused`, block zero |
| 2c | more bytes needed and `peer_done` | `EDGE_REFUSED` | 1 frame | 400 | `http.refused`, block zero |
| 2d | whole request, `MCP-Protocol-Version` + `Mcp-Method` + `Mcp-Name` values above 3,328 bytes | `EDGE_REFUSED` | 1 frame | 431 | `http.refused`, block zero |
| 3 | `frame->now_known` false | `EDGE_REFUSED` | 2 unsynced | 503 | `http.refused`, block with `present` and `mode`, not checked |
| 3a | local mode (`config->local` not NULL) and `Cf-Access-Jwt-Assertion` absent, without a good session | `EDGE_REFUSED` | 3 forged | 403 | `http.refused` with the block (`present` 0, `mode` 1), not checked |
| 4 | enforce mode, a token checked, `caller_admit` says forged (classes forged and stale); or a good session beside a token that does not go with it, or whose address cannot be opened | `EDGE_REFUSED` | 3 forged | 403 | `http.refused` with the block, the path, the kid |
| 5 | `Origin` present and not byte-equal to one of `origins[0 .. origin_count)` (a count above 8 refuses every origin) | `EDGE_REFUSED` | 4 origin | 403 | `http.refused` with the block, the kid |
| 6 | the `endpoints` reader is NULL or returns NULL, a row is damaged, no accepted row holds the path, or the row lacks the verb | `EDGE_REFUSED` | 5 endpoint | 0 (`http.route` answers 404, or 405 with `Allow`) | `http.refused` with the block, the path (256 bytes at most), the kid, the verb |
| 7 | otherwise | `EDGE_RECEIVED` | | | `http.received` with the block, path, kid, email or claim, the three MCP values, body |

The token (`Cf-Access-Jwt-Assertion`) is checked from row 3 on whenever the header is present, in both modes, with
`edgetoken_run(input, scratch, EDGETOKEN_SCRATCH_BYTES, result)`: the keys come from `config->keys`, the issuer and
audience from the configuration, the clock from `frame->now_utc`. A NULL keys reader or NULL records is verdict 1
(today: 9); both are uncheckable and answer the same. Without the header nothing is checked and the block says
`present` 0, except in local mode (row 3a): there the header is the local credential and a missing one is refused at
the edge before any check. In local mode a present credential is compared with `config->local` instead of
`edgetoken_run` (below): a match is `verdict` 0 (`EDGETOKEN_OK`), class pass, identity 1 (email), the configured email,
an empty kid and `times` 0, while a mismatch is `verdict` 8 (`EDGETOKEN_E_SIGNATURE`), class forged, identity 0 and is
refused by row 4. The local check runs in enforce mode whatever `config->mode` says and reports `mode` 1.

The block (`caller_check`, 24 bytes): `present`, `checked` (1 when the check ran), `verdict`, `verdict_class`, `mode`
(2 when `config->mode` is 2 and `config->local` is NULL, else 1: any other value is enforce), `identity` (on verdict 0
only: 1 email, 2 the reader when the token's client id is byte-equal to `config->reader_client_id`, 4 the desk worker
when byte-equal to `config->desk_client_id`, 5 the inbox worker when byte-equal to `config->inbox_client_id`, 3 any
other service; an empty setting matches nothing), `times` and `exp_utc`, `nbf_utc` (each only when its bit is set). A
framing refusal (rows 2a to 2d) has a
zero block; rows 3 and 3a write the block with `present` and `mode` and `checked` 0.

Parts: `kid` when the check read a well-formed kid (128 bytes at most); `email` on verdict 0 with identity 1 (254 at
most); `claim` only in log mode on a verdict other than 0: the unchecked `email` member of the payload, as today's log
mode takes it (254 at most, empty when absent or longer). An email and a claim never share an event.

## Which MCP headers were present (ruling Z1)

`http.received.headers` (byte 47) has bit 1 (`HTTP_HEADER_VERSION`) set exactly when an `MCP-Protocol-Version` line
was present, bit 2 (`HTTP_HEADER_METHOD`) an `Mcp-Method` line, bit 4 (`HTTP_HEADER_NAME`) an `Mcp-Name` line, whatever
the value's length: present is what `httpsrv_header` decides (the name in any case, the first of repeated lines, a
value of blanks trimmed to empty), the same view today's `route.c` hands to `mcp_handle`. The value is the part, 0
bytes for an empty one. A clear bit always has a part of 0 bytes; the edge never writes a part without its bit. Other
headers (`Mcp-Session-Id`, `X-Mcp-Name`) set no bit. So an empty `MCP-Protocol-Version` stays a modern request whose
version is not served, and an empty `Mcp-Method` or `Mcp-Name` stays present and differs from the body, as today.

## Layout written

`http.received` (56 bytes) then, in this order, `path`, `kid`, `email`, `claim`, `version`, `method`, `name`, `body`,
each `*_bytes` long, no padding; `headers` as above. `http.refused` (48 bytes) then `path` (reason 5 only) and `kid`. `head_bytes` counts
the bytes up to and including the first empty line (all bytes read when there is none), `body_bytes` the rest of the
request (of all bytes read for a framing refusal). The fixed part is written last, after the tail and the wipe of the
work memory, so a reader never sees a half-written block.

Failure event: when the work memory is too small, an argument is bad, or the event would not fit `out->capacity`, the
edge writes `http.refused` with a zero block, `conn`, reason 1, status 500 (`out->len` 48), or nothing (`out->len` 0)
when `out->capacity` is below 48. A failure never reads as a pass.

## Memory

`out->event` is also the work memory: the edge needs `out->capacity` of at least 38,959 bytes (`EDGE_MEMORY_BYTES`:
768 bytes of tail room, 15 for alignment, 544 for the check's result, 37,376 of token scratch, 256 for the claim). The
largest event is 65,462 bytes (56 + 256 + 128 + 254 + 3,328 + 61,440); an event that does not fit `out->capacity` is
the failure event. The work memory beyond the event is zeroed before return. The stack stays under 512 bytes per frame.

On every return but `EDGE_NEED_MORE` the frame's `bytes[0 .. min(len, capacity))` are zeroed (the token never
outlives the call); on `EDGE_NEED_MORE` the frame is untouched so the driver can read more into it.

## Differences from today's server

Exactly the two of host.md 1.1 that the edge can produce, and no others:

1. A decoded body above 61,440 bytes is 413 (today 65,536).
2. The three MCP header values above 3,328 bytes together are 431; the 8,192-byte head limit still applies. The query
   string is not stored and counts for nothing.

Differences 3 (a `tools/call` id above 256 bytes), 4 (100 s without a reply) and 5 (four requests at once) lie past
the edge. Both 413 and 431 here are framing statuses and so come before 503 and 403, as every framing status does.

The comparison with today's path (a transcription of `serve.c`, `app_check_caller` and `route_request` over the real
`httpsrv_parse`, `tokencheck_run`, `claims_string` and `route_write`) ran 1,744 requests in release and san: equal
everywhere but those two differences (60 requests) and two noted equivalences (97 requests: verdict 1 for 9 above,
and an empty `email` claim in log mode, which today keeps as an empty email the caller step refuses and the edge
stores as no claim). `tests/edgekit_table.c` pins its result as data; `access_table_test` checks every refusal
status and answer byte for byte.

T545b extended it (ruling Z1) by 720 requests: `MCP-Protocol-Version` absent, empty, served modern or served legacy;
`Mcp-Method` and `Mcp-Name` absent, empty or matching the body; five bodies (`ping` with and without `_meta`,
`tools/list`, `tools/call` with and without `_meta`); no token and a passing one; both modes. Today's answer
(`route_request` over `httpsrv_parse`) is compared byte for byte with the answer of `mcpwrap_route` given an MCP input
rebuilt from the edge's `http.received` alone (a header present exactly when its bit is set) and written in today's
response form. 720 equal, 480 of them with an empty line, in release and san. The same input rebuilt from the lengths
alone, as the edge wrote before T545b, differs on 276, every one with an empty line. The harness reads
`systems/club`, which `lib` may not depend on, so it is kept outside the tree.

## What the calling driver guarantees

- It never calls the edge between a TLS connect and its close: `rs256_verify` installs mbedTLS's global allocator
  hook, so the check must not overlap any HTTPS exchange (D13: one thread, the edge runs only in its own turn).
- `frame->bytes` and `out->event` do not overlap; `out->event` is not read by anyone during the call.
- `frame->now_known` is false whenever the wall clock is not synchronised; `now_utc` is whole seconds.
- `frame->capacity` is the read buffer's size (today 81,920): `len == capacity` with an incomplete request is 413.
- The keys and endpoints readers return the current fold of `signin.keys` and the endpoint rows, or NULL.

## Local access without an outside issuer (design)

A local app such as the factory (#277) serves MCP tools on a single machine without an outside HTTPS sign-in issuer.
Turning authentication off (`ACCESS_MODE=log`) is not acceptable because any local process can reach the loopback
TCP listener (`127.0.0.1`). Every option below obeys `docs/architecture.md` §9.6: no credential or token is ever
written to an event, log line, answer, or error text.

### Options considered

| Option | How it authenticates | Needs outside issuer | Changes to events (§9.6) | Code scope | Fit for factory (#277) |
|---|---|---|---|---|---|
| (a) Local credential table from the credentials file, checked at the edge | Constant-time match of `Cf-Access-Jwt-Assertion` against the single entry loaded from the credentials file (32 to 128 printable ASCII bytes); result stored as today's `caller_check` | No | None: stores `mode=enforce`, `verdict=0`, `identity=email` (or refuses 403); raw credential wiped | `lib/edge/access`, `lib/drv/rootsetup`, `lib/drv/root`, `lib/sim/hostsim` | Good: works immediately over the existing listener and event model |
| (b) MCP over a Unix-domain socket whose file mode is the sign-in | OS filesystem permissions (and optionally peer credentials) on an `AF_UNIX` socket path; shares work with #275 | No | None (caller identity would come from socket metadata rather than a token) | `lib/io/posix_listen`, socket driver, CLI flags, root setup, hostsim | Deferred: needs transport changes outside the edge/root packages |
| (c) No MCP listener for an app that declares none | Not applicable: no listener is bound | No | None | Root wiring and listener setup | Does not fit: the factory needs an MCP surface |

### Chosen option

Option (a) is chosen for the factory. It keeps authentication enforced without an outside HTTPS issuer, requires no
`lib/io/` or socket-driver changes, preserves the existing `http.received` / `http.refused` event layouts and catalog,
and stores only the check verdict and configured email—never the credential. Option (b) remains a good future option
if Unix-domain MCP transport (#275) lands; option (c) suits headless apps that do not expose MCP at all.

### Opt-in and safety rules

- An app gets local mode only when **both** its own code sets `root_config.local_access = true` **and** its
  credentials file sets `ACCESS_MODE=local` and a valid `ACCESS_LOCAL_TOKEN` (optionally `ACCESS_LOCAL_EMAIL`,
  defaulting to `local@localhost`).
- No credentials-file key, command-line argument, environment variable, build flag, macro, or buckconfig value alone
  can turn local mode on.
- An app that does not opt in (`local_access == false`, today every app: club, demo, desk) behaves identically to
  before with any credentials file: `ACCESS_ISSUER` and `ACCESS_AUDIENCE` are still required with today's error texts,
  `ACCESS_MODE=local` is refused with `ACCESS_MODE must be log or enforce`, and `ACCESS_LOCAL_TOKEN` /
  `ACCESS_LOCAL_EMAIL` are ignored.
- An app that opts in but has `ACCESS_ISSUER` and `ACCESS_AUDIENCE` in `ACCESS_MODE=enforce` or `log` behaves
  exactly as an app that did not opt in; local mode is not in effect.
- In local mode, `ACCESS_ISSUER` and `ACCESS_AUDIENCE` must not be set alongside `ACCESS_MODE=local`, alone or
  together; startup refuses them with `ACCESS_MODE=local cannot be combined with ACCESS_ISSUER or ACCESS_AUDIENCE`.
  The issuer host pushed at startup is empty (no HTTPS key fetch).
- `ACCESS_LOCAL_TOKEN` must be 32 to 128 printable ASCII bytes; a shorter or invalid value refuses the start with
  `ACCESS_LOCAL_TOKEN must be 32 to 128 printable ASCII characters` (the value is never printed). `ACCESS_LOCAL_EMAIL`
  must be 1 to 254 printable ASCII bytes. The table holds one entry (`EDGE_LOCAL_MAX` = 1), loaded from these keys.
- Presented credentials are compared in constant time over the full zero-padded `EDGE_LOCAL_TOKEN_MAX` (128) bytes of
  the configured entry, with the presented length folded into the result; there is no branch that depends on the
  configured credential's bytes or on its length; the length (32 to 128) is checked once, at start.
- A missing credential in local mode is refused at the edge (`http.refused`, reason `forged`, status `403`) before the
  origin check (row 3a). A non-matching credential is refused with `verdict=8` (`EDGETOKEN_E_SIGNATURE`),
  `verdict_class=1` (forged), reason `forged`, status `403`. A matching credential writes `http.received` with
  `present=1`, `checked=1`, `verdict=0`, `verdict_class=0`, `mode=1` (enforce), `identity=1` (email), an empty kid,
  `times=0`, and the entry's configured email.
- An empty or oversized local table (`count == 0` or `count > EDGE_LOCAL_MAX`) fails closed and refuses every request
  with status `403`. The frame bytes holding the credential are wiped on every return other than `EDGE_NEED_MORE`,
  and `root_access` (holding the local table) is wiped on exit.

### Generating and rotating the credential

Generate at least 32 random bytes, encoded as printable ASCII, for example 32 bytes as hex (`head` gives 64 hex
characters, `openssl` gives 64):

    head -c 32 /dev/urandom | xxd -p -c 64
    openssl rand -hex 32

It lives in `ACCESS_LOCAL_TOKEN` in the credentials file (never in a committed file or the repository). To rotate it,
change `ACCESS_LOCAL_TOKEN` in the credentials file and restart the app: there is no stored state, so the old value
stops working at once.

### Exposure and replay

The local credential is a bearer secret sent in clear text in the `Cf-Access-Jwt-Assertion` header over plain HTTP.
Only the loopback listener (`127.0.0.1`) limits who can try it; any local user or process may try it. Any tunnel, port
forward or proxy that forwards the port exposes the credential to whoever can reach that tunnel or proxy. There is no
rate limit and no expiry: a captured credential works until it is rotated. Use this mode for an app on the owner's
own machine, never for a deployed binary.

### Caller identity and rights

A local caller is recorded exactly like an issuer-verified sign-in of `ACCESS_LOCAL_EMAIL` (default `local@localhost`):
`mode=enforce`, `verdict=0`, `verdict_class=0`, `identity=1` (email), and the configured email. Only the empty key id
(`kid`) and the zero times (`times`, `exp_utc`, `nbf_utc`) differ. Nothing marks a call as local, so downstream code
and an audit cannot tell them apart. The credential's holder has every right of that email, whatever the directory
grants it, and that email is written into every received event. Choose an email that is not a real person's hosted
identity. An email equal to Front's service email (ASCII case-insensitively) refuses every call, because
`caller_admit` reserves the service email.

## A session of our own pages

`config.door` is optional. Its type stands in `access_door.h`, apart from `access.h`: that header brings the catalogs of people and sessions, and an
application without a door may have types of its own with the same names. Without it nothing changes, byte for byte (`access_record_test` holds the digest of the events of 1,724
requests, taken before this part existed). With it a request with a good session (`lib/edge/sessioncheck`) becomes the same
`http.received` as after an outside sign-in: `present` 1, `checked` 1, `verdict` 0, `mode` 1, `identity` 1, `times` 0, and the plain
address of the person. A session that is over, unknown or not from our own page counts as none.

| Mode | Token | Session | Result |
|---|---|---|---|
| outside sign-in | good | none | person of the token |
| outside sign-in | none | good | person, `door:N` |
| outside sign-in | good | good | same person: `door:N`; two people: 403 |
| outside sign-in | bad | any | 403 |
| outside sign-in | none | none or over | received without a caller |
| local | good | none | program, `local` |
| local | none | good | person, `door:N` |
| local | none | none or over | 403 |
| local | good | good | 403: a browser never has the token, and a program has no session |
| local | bad | any | 403 |

- **The kid says how the request came in**: `door:` and the number of the session, or `local`. A token whose own kid is `local` or begins
  with `door:` leaves the kid empty. This holds only with a door: without one the kid of a token is stored as it came, and the kid of
  a local token stays empty.
- **Beside a good session every token must prove the same mail address** (ASCII letters without case). A token that is bad, over, not
  checkable, of a service or of somebody else is refused with 403. So is a session whose address cannot be opened (`address` gives 0 or
  more than 254). The reason is *forged*; what the check of the token said stays in the event.
- **`address`** gives the plain mail address of a person: the state holds it sealed, and `lib/edge` has no keys.
- **`GET` and `HEAD` need no `Origin`**; a foreign one is still refused by row 5. Every other verb needs `Origin` equal to `door.origin` and
  `Sec-Fetch-Site: same-origin`, each exactly once.
- **`edge_access_ready(config)`** says whether a configuration may start: with a door never in log mode, never with a missing part, and
  `door.origin` must stand in `origins`. A driver asks it at the start. A frame with such a configuration is answered with the failure event (500).
- `used` may be told of a session although the request is refused afterwards.

**The cookie is wiped** from the whole request before anything of it is stored, whether or not somebody is let in: `sessioncheck_wipe`,
and then each further copy of the first 43 signs of `__Host-door` in the `Cookie` line, also in the path, a stored header or the body. Rows
2a to 3 store nothing of the request. Of several
`Cookie` lines, which open nothing, copies are looked for of two values at most: the first in the first line and the first in the head. Only the
exact signs are found, not another spelling of them, such as with percent signs.

## Tests

`access_table_test` (pinned outcomes of 1,724 requests, answers byte for byte, and for every received one the
`headers` bits against the lines the request has), `access_order_test`, `access_caller_test`, `access_closed_test`
(memory bounds, bad arguments, no unearned pass), `access_store_test` (damaged rows, keys, origins, modes,
configuration), `access_layout_test` (offsets of every field and part), `access_headers_test` (the eight combinations
of the three MCP lines, each with an empty and a non-empty value; blanks, name case, repeated lines, look-alike
names). `access_local_test` (local mode: one matching entry is received with its configured email and no credential
in the event, a wrong, missing or one-byte-longer credential is refused 403, an empty or oversized table fails closed,
unsynced, origin and enforce are retained). `access_record_test` (the recorded bytes). With a door: `access_door_table_test` (each row of the
table above, with and without the door), `access_door_rules_test`, `access_door_wipe_test`. Fuzz: `access_request_fuzz` (request bytes against fixed stores, with empty MCP lines put before the fuzzed
bytes on request) and `access_store_fuzz` (arbitrary bytes and extreme counts in the key records and endpoint rows
against fixed requests). Both check the event against the catalog (`evcat`), the frame wipe, no secret in the event,
and that no pass is unearned; the request fuzz also checks that no part is written without its bit and that every
empty line it put is recorded as present and empty. `access_door_fuzz`
runs each request with and without the door: without the name of the cookie both events are equal, a name is only given for the session
that was sent, and no event holds the cookie.
