# Design note: a pushed UI stream and the event log

*Issue #271 · status: design note (no code; wire format is #274)*

This note decides how a long-lived, bidirectional UI stream fits Simple's rule that every event is stored
(`docs/architecture.md:582-584`). It covers what enters the event log, where screen messages are produced,
what happens on reconnect, per-connection state and capacities, reconnect-churn and action bounds, and the
open questions left for owner sign-off before implementation.

## Decisions

1. **Lifecycle and actions are stored events** (`ui.opened`, `ui.action`, `ui.closed`, `ui.refused`), shaped
   as fixed structs inside the 256-byte fixed and 64 KB event caps (`lib/rt/evcontract/evcontract.h:11-13`).
2. **Screen messages are derived, not stored (option (a) confirmed; departs from decided rule).** The driver
   renders selector state directly without outbound request events; replay checks each surface monotonically
   against committed groups, not whole-screen atomicity (**Open question 1**).
3. **Every disconnect starts a new session with a full resend** streamed per message using a per-slot
   `open_surfaces` table and resend cursor; one shared 64 KiB `render_buf` renders one message at a time.
4. **A full outbound queue marks `stale = 1` instead of closing (departs from Done-when 4).** Derived screens
   lose nothing by skipping intermediate states; only a `UI_STALL_MS = 10,000` stall closes (**Open question 2**).
5. **Static capacities bound memory and prevent silent loss of sessions or actions.** Excess connections are
   accepted and immediately closed (counted in deferred `ui.refused`, **Open questions 3–4**); empty lines,
   oversized lines, and render overflows close with `ui.closed`.
6. **Admission and action-byte windows bound worst-case log growth (departs from driver-policy rules).**
   12 opens/min and 64 KiB/min of `ui.action` event bytes cap worst-case growth at `4,012,800 B/hour`
   (`4.01 MB/hour`, `3.83 MiB/hour`) before raw-file framing (**Open questions 3–5**).
7. **Polling is rejected.** A polled 20 KB view at 1 req/s stores `72.00 MB/hour` (`68.66 MiB/hour`) per viewer
   even when nothing changes.

## Open questions

1. **Will the owner accept Decision 2's exception to "Effects are event-based" and the decided driver shape?**
   - `docs/architecture.md:73`, `:671-672`, `:745-746`, and `:755` require every driver write to be driven by
     a stored request event. Writing derived bytes directly from selector state breaks that rule.
   - *Option A (Decision 2, departure):* No outbound request event. The driver calls a pure render function
     on selector state and writes JSONL directly to the socket. *Cost:* requires owner sign-off; the replay
     test proves per-surface monotonicity against committed groups, not whole-screen atomicity or which
     intermediate groups a slow socket skipped.
   - *Option B (strictly follow the decided rule, view module):* Emit every outbound frame as an event,
     like `http.send` (`lib/mod/http/catalog/http_catalog.h:111-118`). *Cost:* every UI update is stored
     twice (the domain fact plus the rendered JSON). For a 20 KB view (20,000 B) sent to 4 viewers at
     1 update/s: `4 × 20,000 = 80,000 B/s` = `288,000,000 B/hour` (`288.00 MB/hour` decimal, `274.66 MiB/hour`
     binary), before headers and framing.
   - *Option C (middle way: small render-record event):* Store a compact `ui.rendered` event per render
     containing only `(conn, seq, bytes, sha256[32])`—fixed part `8 + 8 + 8 + 32 = 56` bytes (`88` bytes
     total with the 32-byte event header), no tail. At 1 update/s × 4 viewers: `4 × 88 = 352 B/s` =
     `1,267,200 B/hour` (`1.27 MB/hour` decimal, `1.21 MiB/hour` binary). *Cost:* adds a small event per
     render in return for an explicit log anchor and byte-hash verification.
2. **Will the owner accept Decision 4's departure from Done-when 4 on a full outbound queue?**
   - Issue Done-when 4 states that past each capacity (bytes queued per connection included), "the connection
     closes with a reason event". Decision 4 keeps the connection open and marks `stale = 1` instead.
   - *Option A (Decision 4, departure):* Mark `stale = 1`, skip intermediate groups, and re-evaluate against
     the latest committed group once the socket drains; close only after `UI_STALL_MS = 10,000` with zero
     bytes drained (`stalled_write`). *Cost:* departs from Done-when 4; a slow reader can briefly mix groups
     across surfaces until it catches up.
   - *Option B (follow Done-when 4 strictly):* Close with a `ui.closed` reason event (`queue_full`) as soon
     as `send_buf` cannot accept the next rendered message. *Cost:* triggers JUI's immediate reconnect loop
     (backoff resets to 250 ms whenever `connect()` succeeds), causing the reconnect churn of Decision 6 and
     interrupting real viewers during transient bursts.
3. **Will the owner accept placing admission, connection-limit, and action-rate policy in the driver?**
   - `docs/architecture.md:747-748` says "A driver parses nothing and decides nothing", and
     `docs/architecture.md:327-330` says the system chooses what happens at a cap. Decisions 5 and 6 put
     `UI_MAX_CONN`, `UI_MAX_OPENS_PER_MIN`, and `UI_MAX_ACTION_BYTES_PER_MIN` in the driver.
   - *Option A (Decisions 5–6, departure):* Keep these caps in the driver using one shared monotonic window.
     *Cost:* departs from `:747-748` and `:327-330`, and because the Unix socket carries no credentials on
     the wire, one looping local client can exhaust all 12 openings/min and lock out a real viewer (which
     also resets its backoff to 250 ms whenever `connect()` succeeds).
   - *Option B (pure policy module):* Emit a connection-attempt event into a pure module that decides
     whether to admit or refuse and emits a close/refuse event back to the driver. *Cost:* restores the
     decided rule, but logs every refused attempt before closing it, losing the coalesced churn bound unless
     the driver still throttles.
4. **Is losing up to 60 s of unflushed `ui.refused` counts on a hard crash acceptable?**
   - Stored events never change, so `ui.refused` is flushed at the end of its 60-second monotonic window (or
     on clean stop). A crash before window expiry loses the in-memory `count` for active window(s)—at most
     2 counters and 60 s of refusal counts, which departs from "never silent loss" for refusal counts only
     (no accepted session or `ui.action` is lost).
   - *Option A (deferred-window flush, current design):* Accept that crash gap; steady-state cost is at most
     `2 reasons × 60/hour × 48 B = 5,760 B/hour` (`5.76 KB/hour` decimal, `5.625 KiB/hour` binary).
   - *Option B (emit every refusal immediately):* No crash loss for refusal counts, but one client looping
     every 250 ms emits `4 × 48 B/s = 192 B/s = 691,200 B/hour` (`691.20 KB/hour` decimal, `675.00 KiB/hour`
     binary) *per client* before framing.
5. **Confirm the inbound `ui.action` rate cap (`UI_MAX_ACTION_BYTES_PER_MIN = 65,536` B/min).**
   - Without a cap on `ui.action`, a looping client sending one 16 KiB line and then an empty line (closed as
     `bad_frame`) at 12 sessions/min (`720/hour`) stores `720 × 16,432 B = 11,831,040 B/hour` (`11.83 MB/hour`
     decimal, `11.28 MiB/hour` binary) from `ui.action` alone (total `11,911,680 B/hour` with lifecycle
     events), and a single long-lived session sending continuously is unbounded.
   - Decision 6 caps total stored `ui.action` event bytes (header + fixed + tail) at `65,536` B/min
     (`3,932,160 B/hour` = `3.93 MB/hour` decimal, `3.75 MiB/hour` binary), closing the offending connection
     with `ui.closed` reason `9` (`action_rate_limit`). Raising or lowering this cap scales the worst case
     linearly; leaving it uncapped removes the worst-case bound.
6. **How are secrets and personal data kept out of `ui.action`?**
   - `ui.action` stores every inbound client line verbatim in the append-only raw event file. Simple forbids
     secrets in any event (`docs/architecture.md:658-660`) and requires personal data to be encrypted per
     person on the client (`docs/architecture.md:648-651`). Nothing in the driver can stop a screen from
     sending secret values, so any rule against secrets binds the screens (views) that define actions.
   - *Option A (MVP):* Disallow screens that collect secrets or unencrypted personal data on this stream;
     check via view/schema review and tests confirming no action carries secret-typed fields.
   - *Option B (edge scrubbing / refusal):* Before storage, the driver hands each inbound line to a pure
     edge module (`docs/architecture.md:661-663`) that strips or refuses fields marked secret and requires
     client-side encryption for personal data. *Cost:* requires schema awareness at the edge before
     `ui.action` is pushed.
7. **Confirm the assumed A2UI server-to-client message names in `#274`.**
   - This note assumes `createSurface`, `updateComponents`, `updateDataModel`, and `deleteSurface`. The
     quoted JUI text below names only `createSurface` and `surface_delete`; exact message names and wire
     format belong to `#274` and must be confirmed against JUI.
8. **What is the final inbound line-length cap (`UI_LINE_MAX`)?**
   - This note sketches `16,384` bytes (16 KiB) for `ui.action`, well under `EV_MAX_PAYLOAD_BYTES`
     (`65,504` bytes, `lib/rt/evcontract/evcontract.h:13`). Raising it up to `65,488` bytes (`65,504 - 16`)
     allows larger client messages at the cost of larger per-slot static read buffers.
9. **How should `ui.closed` interact with `wait_kinds` / deferred closes?**
   - For HTTP, `lib/drv/socket/README.md:104-116` allows `http.closed` to wait for the next committed group
     (or at most 1 s). Whether `ui.closed` should also use `evhost_config.wait_kinds` or commit
     immediately affects group-commit latency and log size under reconnect churn.
10. **Where does the Unix socket listener and its file mode live?**
    - JUI relies solely on the socket file's mode and its directory's mode (for example `0600`) for access
      control (JUI `docs/transport.md`, Unix-domain socket). Today's `lib/drv/socket` binds a `plis_t`
      loopback listener for plain HTTP (`lib/drv/socket/README.md:3-5`, `lib/drv/socket/socket.h:42-44`);
      whether `AF_UNIX` extends `plis_t` or lives in a separate UI stream driver is not settled here.
11. **Who owns the caller identity on `ui.action`?**
    - `docs/architecture.md:367-369` puts caller identity in the request payload and leaves open whether
      every chain's first event must carry it (`docs/architecture.md:998-999`). For a local `0600`
      Unix socket, the client sends no credential on the wire (JUI `docs/transport.md`, Unix-domain socket).
      Whether `ui.action` carries a local-owner tag, peer credentials (`SO_PEERCRED`), or nothing is open.
12. **Does JUI accept a second `createSurface` for an already-open surface inside the same session?**
    - Decision 3 avoids this question by tracking open surface IDs per slot and sending `createSurface` only
      for new surfaces. If a future change wants to drop that per-slot table and re-send `createSurface`
      mid-session, JUI's duplicate-`createSurface` behaviour must be verified or specified first.

## Why a polled UI is not acceptable

Every event in Simple is stored in the append-only raw event file, reads and replies included
(`docs/architecture.md:582-584`). In the served demo, a single `tools/list` read already stores 4 records
and 1,576 bytes (`apps/demo/root/README.md:45-47`). If a UI polled a 20 KB view (`20,000` bytes) once per
second, each poll would store at least that 20 KB reply (plus the request event and headers):
`20,000 B/s × 3,600 s = 72,000,000 B/hour` (`72.00 MB/hour` decimal, or `68.66 MiB/hour` binary) for a
single viewer, which is `1,728,000,000 B/day` (`1.73 GB/day` decimal, `1.61 GiB/day` binary) and
`630,720,000,000 B/year` (`630.72 GB/year` decimal, `587.40 GiB/year` binary). At the current socket driver
cap of 4 concurrent connections (`SOCK_CONNECTIONS = 4`, `lib/drv/socket/socket.h:13`), four viewers polling
continuously would store `288,000,000 B/hour` (`288.00 MB/hour` decimal, `274.66 MiB/hour` binary),
`6.91 GB/day` decimal (`6.44 GiB/day` binary), and `2.52 TB/year` decimal (`2.29 TiB/year` binary)—nearly
all of it redundant copies of unchanged state. Pushing derived screen updates from selector state avoids
logging those reads and replies while still storing every state-changing input.

## Client contract (JUI, already merged)

The client side is fixed by JUI's `docs/transport.md` ("Unix-domain socket"):

> | `unix:PATH` | stream and actions over one `AF_UNIX` stream socket at absolute `PATH` (at most 107 bytes): JSONL in both directions |

> - **A new connection is a new A2UI session.** At the disconnect the transport emits `surface_delete` for every open surface of the
>   old session as one committed batch (`protocol_close_surfaces`), drops the JSON still queued for the old agent, and aborts an action
>   `POST` in flight. The batch comes before any record of the new session, so a re-sent `createSurface` never collides. [...]

> - The client opens a non-blocking `AF_UNIX` `SOCK_STREAM` socket and connects to `PATH`. There is no name resolution, no handshake
>   and no head: once connected, `state` becomes `open`, `sessions` increments, `failures` resets and `http_status` stays 0. [...]
> - **Framing, server to client**: raw JSONL, the same as an `http://` stream body—one A2UI message per line, fed into the protocol
>   as bytes arrive. Backpressure stops reading the socket while the protocol refuses input.
> - **Framing, client to server**: on the same connection, each JSON line the protocol produces (actions, errors and the other
>   messages under [Messages to the agent]) is written as is, one line ending in `\n`. `action_url` is ignored.
> - **End of a connection**: there is no close frame on a raw socket and no clean end over `unix:`. The server closing the connection
>   (EOF) or any socket error is a disconnect, whether at a line boundary or inside a line: a cut line is discarded
>   (`protocol_discard`), the `surface_delete` batch of the old session comes out, the backoff applies (`retry_first` doubling up to
>   `retry_cap`), and the next connection is a new A2UI session. `transport_close` by the caller is the only way to stop.
> - **Access control**: the client does not check the server's identity. Access is controlled solely by the socket file's mode (and
>   its directory's), which the server sets (for example `0600`).

Client backoff defaults: first retry 250 ms, doubling per failure up to 8 s; open timeout 5 s.

What this binds on the server:

- One `AF_UNIX` stream carries both directions as raw JSON lines (no HTTP wrapper, no handshake, no close
  frame).
- Any EOF or socket error from either side is a disconnect; the client deletes all open surfaces and
  reconnects as a new A2UI session.
- Because the client has no surfaces after disconnect, the server must send a full set of current surfaces
  on every new connection. There is no resume token and no "send changes since sequence N".
- Expected Linux `AF_UNIX` behaviour (not cited from this repository; `#272`'s real-socket tests must pin
  it): a non-blocking `connect()` succeeds as soon as the kernel listen backlog has room (even before
  `accept()`), and fails immediately with `EAGAIN` when the backlog is full. Whenever `connect()`
  succeeds, JUI resets `failures` to 0—so accepting and immediately closing yields a 250 ms retry instead
  of backing off to 8 s, which is why Decision 6 bounds admission rate and coalesces `ui.refused`.

## What is stored: catalog entries

Today's event contract caps the event header at 32 bytes (`EV_HEAD_BYTES`), the fixed struct at 256 bytes
(`EV_MAX_FIXED_BYTES`), and the total event at 65,536 bytes (`EV_MAX_EVENT_BYTES`, leaving
`EV_MAX_PAYLOAD_BYTES = 65,504` bytes for fixed part plus variable tail) (`lib/rt/evcontract/evcontract.h:9-13`).
Catalog entries are little-endian, fixed-width C structs with explicit padding and no pointers, followed
by at most one variable tail (`docs/architecture.md:435-441`).

Four events enter the log for a UI stream (shaped after `lib/mod/http/catalog/http_catalog.h:104-118`,
with no catalog lock file or kind numbers assigned yet):

| Entry | Fixed part | Tail (max) | Max total event (`+ 32 B` head) |
|---|---|---|---|
| `ui.opened` | 16 bytes | none | 48 bytes |
| `ui.action` | 16 bytes | bytes, 16,384 bytes | 16,432 bytes |
| `ui.closed` | 24 bytes | none | 56 bytes |
| `ui.refused` | 16 bytes | none | 48 bytes |

All four are well within the 256-byte fixed-part limit and the 64 KB event limit.

### `ui.opened`

Emitted by the UI stream driver when a connection is accepted into a slot.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | `u64` | connection identifier (`starts << 32 | counter`, matching `lib/drv/socket/README.md:27`) |
| 8 | `slot` | `u8` | slot index, `0..UI_MAX_CONN - 1` |
| 9 | `reserved` | `u8[7]` | zero |

No tail.

### `ui.action`

Emitted by the UI stream driver for each complete `\n`-terminated line received from the client within
the line-length and action-rate caps. Secrets and personal data are governed by **Open question 6**;
because the driver parses nothing, any rule against secrets binds the screens (views) that define actions.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | `u64` | connection identifier |
| 8 | `bytes` | `u32`, `1..16384` | length of the line in the tail (without trailing `\n`) |
| 12 | `reserved` | `u32` | zero |

Tail: **bytes as received** (up to `UI_LINE_MAX = 16,384` bytes, excluding the trailing `\n`; see
**Open question 8**). The driver parses nothing and does not guarantee UTF-8 or valid JSON; the consuming
pure module validates both.

**Empty line (`\n` with 0 bytes before it):** Decision 5 closes the connection with `ui.closed` reason
`7` (`bad_frame`). `bytes` stays `1..16384`; empty lines are never silently discarded.

### `ui.closed`

Emitted by the UI stream driver whenever a connection that emitted `ui.opened` ends, for any reason.
Follows the `http.closed` pattern (`lib/mod/http/catalog/http_catalog.h:54-60,104-109`) and the driver
mapping table pattern (`lib/drv/socket/src/socket_close.c:8-12`), widened to `u64 sent` because a
long-lived stream can transfer more than 4 GiB.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | `u64` | connection identifier |
| 8 | `sent` | `u64` | total bytes accepted by the socket on this connection |
| 16 | `drop_bytes` | `u32` | incomplete inbound line bytes in `read_buf` discarded on close (`0` at a line boundary) |
| 20 | `reason` | `u8`, `1..9` | `1` peer gone, `2` send failed, `3` line too long, `4` stalled write, `5` server stop, `6` unknown, `7` bad frame (empty line), `8` render overflow, `9` action rate limit |
| 21 | `reserved` | `u8[3]` | zero |

No tail. `unknown` (`6`) is reserved for future catalog stability and is never written by the driver,
mirroring `HTTP_CLOSED_UNKNOWN` (`lib/drv/socket/README.md:79-82`).

Note: in `lib/drv/socket/src/socket_close.c`, `push_closed` (`:27-34`) and `sock_close` (`:99-102`)
always emit `http.closed`, whereas `sock_drop` (`:104-107`) closes and frees a slot with no notice—used
for connections that never pushed a request event (`lib/drv/socket/README.md:51-53`). Because `ui.opened`
is pushed on accept, every accepted UI stream connection gets both `ui.opened` and `ui.closed` (except
on a process crash, where restart treats every connection of the old start as closed, matching
`lib/drv/socket/README.md:109-112,150-152`).

### `ui.refused`

Emitted when a connection is accepted and immediately closed at the connection limit (`UI_MAX_CONN`) or
under the per-driver admission window (`UI_MAX_OPENS_PER_MIN`), without allocating a slot or emitting
`ui.opened`. Keeps `ui.closed` strictly paired with `ui.opened`.

Because stored events never change, `ui.refused` is **not** written at the first refusal and mutated
later. Instead, the driver keeps one pending counter per refusal reason in driver memory
(`{first_conn, count, window_start_ms, active}`):

- On the first refusal of a reason when its slot is inactive, the driver sets `active = 1`, records
  `first_conn`, sets `count = 1`, and records `window_start_ms`.
- Additional refusals of the same reason within the 60-second monotonic window increment only the
  in-memory `count` (saturating at `UINT32_MAX`).
- **What wakes the driver:** the driver's `idle_ms` port callback returns the remaining time until the
  earliest active window reaches `window_start_ms + 60,000`, waking the host loop even if no further
  connections arrive.
- **When written:** at window expiry (or on clean server stop), the driver emits one immutable `ui.refused`
  event and clears that reason's in-memory counter.
- **What a crash loses:** a hard crash before the 60-second window expires loses the unflushed in-memory
  `count` (at most 60 s of refusal counts per reason, up to 2 pending counters). No accepted session or
  `ui.action` is lost. Owner sign-off on this gap is **Open question 4**.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | `u64` | `starts << 32 | counter` of the first refused connection in this coalesced window |
| 8 | `count` | `u32`, `1..UINT32_MAX` | number of refused attempts represented (`1` if not coalesced) |
| 12 | `reason` | `u8`, `1..2` | `1` connection limit reached, `2` admission rate limit reached |
| 13 | `reserved` | `u8[3]` | zero |

No tail. Fixed part is 16 bytes (`48` bytes total with the 32-byte event header).

## Where screen messages are made

This design confirms **option (a)**: screen messages are produced by a pure library function that the UI
stream driver calls on a selector's state, so the messages are **derived and not stored**.

- **Conflict with decided rules (Open question 1).** Option (a) has the driver write outbound bytes with no
  request event. That departs from the decided driver shape ("a request event in, I/O, a result event out",
  `docs/architecture.md:73`, `:745-746`; table at `:755`) and from §10 ("Effects are event-based",
  `docs/architecture.md:671-672`). Existing read-only selector callbacks in `rootserve`—`rows_of` for
  `endpoints.table` (`lib/drv/rootserve/src/rootserve_drivers.c:19-23`, wired at `:58`), `root_keys_of`
  (`:8-11`), and `pace_of` (`:13-17`)—are only a weak precedent because the edge uses them to frame
  *incoming* requests, not to produce outbound writes.
- **Why (a) is still chosen: storage arithmetic.** Option (b)—a view module
  (`docs/architecture.md:806-807`) that emits every outbound screen message as an event—stores every
  rendered UI frame in the raw event file (`docs/architecture.md:582-584`). Pushing a 20 KB view to 4
  viewers at 1 update/s writes `80,000 B/s` = `288,000,000 B/hour` (`288.00 MB/hour` decimal,
  `274.66 MiB/hour` binary) of derived output on top of the input events. A middle-way `ui.rendered`
  event carrying only `(conn, seq, bytes, sha256)` costs `88 B` per render (`352 B/s`, `1.27 MB/hour`
  decimal / `1.21 MiB/hour` binary at 1 update/s × 4 viewers).
- **Determinism.** The render function itself is pure and reads only selector state folded from the stored
  log (`docs/architecture.md:201-211`, `:375-391`), never clocks, globals, or I/O.

### Per-surface guarantee and replay test for option (a)

Every committed group in the raw event file ends in a 40-byte `RAWFILE_COMMIT` record
(`lib/rt/rawfile/rawfile.h:17`, `:35`; `lib/rt/evhost/README.md:250-251`), so group boundaries are in the
log.

Because the driver sends per-surface messages using unlogged runtime state (`open_surfaces`,
`resend_surface`, `resend_step`, `stale`, `send_buf`, and socket drain speed), **whole-screen atomicity is
not guaranteed**: when `send_buf` fills mid-update or mid-resend, surface A may reflect a newer committed
group than surface B until the slot drains and catches up.

- **Guarantee (per surface, monotonic):** within one open session, after each complete message affecting
  surface `s` is applied to the client's surface model, surface `s` matches the pure render output for
  surface `s` at some committed group `g_s` between `ui.opened` and `ui.closed`, and `g_s` never decreases
  for surface `s` (`g_{s,1} <= g_{s,2} <= ...`). A `deleteSurface` for `s` corresponds to a committed group
  `g_s >= g_{s,prev}` where `s` is absent. No duplicate `createSurface` is emitted for an already-open
  surface.
- **Replay test** (computable from the raw event file alone, using a simulated host and listener as in
  `lib/drv/socket/README.md:194-212` and `apps/demo/root/README.md:13-15`):
  1. Run a scripted sequence of inputs (`ui.opened`, `ui.action` lines, domain events, slow-reader
     backpressure, mid-resend commits, stalled writes, and disconnects) against the live host with the UI
     stream driver attached. Capture the exact byte stream delivered to each simulated client connection up
     to disconnect/EOF.
  2. Read **only** the recorded raw event file. Replay the log through selectors alone
     (`docs/architecture.md:387-390`), stopping at each `RAWFILE_COMMIT` record. At every committed group
     boundary `g`, compute the pure render output of each present surface `s`.
  3. For each connection (bounded by its `ui.opened` group `g_open` and `ui.closed` group `g_close`),
     start with an empty client surface model and apply each captured complete JSONL message in order.
     After each message for surface `s`, verify:
     - `createSurface(s)`: `s` is not already open in the model, and `s` exists in some committed group
       `g` with `g_open <= g <= g_close` and `g >= g_s_prev`.
     - `updateComponents(s)` / `updateDataModel(s)`: the resulting components / data model of `s` matches
       the rendered components / data model of `s` at some committed group `g` with `g_s_prev <= g <= g_close`.
     - `deleteSurface(s)`: `s` is currently open in the model, and `s` is absent in some committed group `g`
       with `g_s_prev <= g <= g_close`.
     - Any partial trailing message cut by close is a byte prefix of a message rendered for some surface at
       a committed group `g <= g_close`.
     - `ui.closed.sent` equals the exact total bytes accepted by the socket.
     Any divergence fails the test. This test does *not* check which intermediate groups were skipped or
     require all open surfaces to match the same group simultaneously.

## Reconnect and per-connection state

Because JUI closes all surfaces on disconnect and opens a new session with no resume state (JUI
`docs/transport.md`, Unix-domain socket), the protocol keeps no state across disconnects. Inside one open
session, this note **assumes** the A2UI server-to-client message types `createSurface`, `updateComponents`,
`updateDataModel`, and `deleteSurface` (only `createSurface` and `surface_delete` appear in the quoted JUI
text; `#274` must confirm all four names and their wire fields against JUI—**Open question 7**):

1. **On connect (`ui.opened`):** the driver allocates a free slot, pushes `ui.opened`, sets `needs_sync = 1`
   (distinct from `last_version == 0`, which can be a real selector version), resets `resend_surface = 0` and
   `resend_step = 0`, and streams an initial full resend once `ui.opened` commits, one message at a time
   through the shared `render_buf` into `send_buf`: for each surface, `createSurface` (step `0`, recording
   the ID in `open_surfaces`), `updateComponents` (step `1`), `updateDataModel` (step `2`).
   - *If selector state changes mid-resend:* already-sent surfaces reflect the earlier group and remaining
     surfaces reflect the newer group; once `needs_sync` clears, normal updates bring any changed or
     removed surface up to date. The per-surface monotonic guarantee still holds.
2. **On subsequent selector updates inside the same open session:** compare the current surface set against
   the slot's `open_surfaces` table. Emit `createSurface` (and add to the table) only for surfaces not yet
   open in this session, `updateComponents` / `updateDataModel` for already-open surfaces, and
   `deleteSurface` (and remove from the table) for surfaces that went away. If `send_buf` cannot accept a
   message rendered into `render_buf`, discard `render_buf`, set `stale = 1`, and re-evaluate against the
   latest committed state once the socket drains.
3. **On disconnect (`ui.closed`):** the driver closes the socket, records `drop_bytes = read_len`, zeroes
   the slot's buffers and `open_surfaces` table (matching `lib/drv/socket/README.md:165-167`), pushes
   `ui.closed`, and frees the slot. No surface state is retained for the closed connection.

What the server holds per connection (all static memory inside the driver struct, no allocation,
matching `lib/drv/socket/socket.h:53-77`):

| Field | Size / type | Purpose |
|---|---|---|
| `conn` | `uint64_t` (8 B) | `starts << 32 | counter` |
| `last_version` | `uint64_t` (8 B) | selector version last rendered for this slot |
| `sent` | `uint64_t` (8 B) | total bytes accepted by the socket (reported in `ui.closed`) |
| `last_drain_ms` | `uint64_t` (8 B) | monotonic timestamp of the last byte accepted by the socket (`UI_STALL_MS`) |
| `read_len`, `send_len`, `send_off` | `uint32_t` × 3 (12 B) | buffer cursors |
| `surface_count` | `uint8_t` (1 B) | number of open surfaces tracked in this session (`0..UI_MAX_SURFACES`) |
| `needs_sync` | `uint8_t` (1 B) | `1` until the initial full resend completes (distinct from `last_version == 0`) |
| `stale` | `uint8_t` (1 B) | `1` when `send_buf` filled and intermediate groups were skipped |
| `phase` | `uint8_t` (1 B) | `FREE`, `OPEN`, `PENDING_CLOSE`, `NOTICE` (deferred `ui.closed` while inlet holds) |
| `resend_surface` | `uint8_t` (1 B) | next surface index during an in-progress full resend (`0..UI_MAX_SURFACES - 1`) |
| `resend_step` | `uint8_t` (1 B) | next message step for `resend_surface` (`0` create, `1` components, `2` data model) |
| `reserved` | `uint8_t[6]` (6 B) | zero padding for 8-byte alignment |
| `open_surface_lens` | `uint8_t[UI_MAX_SURFACES]` (16 B) | byte length of each tracked surface ID |
| `open_surfaces` | `uint8_t[UI_MAX_SURFACES][UI_SURFACE_ID_MAX]` (512 B) | surface IDs currently open in this session |
| `read_buf` | `UI_LINE_MAX + 1` (16,385 B) | incomplete inbound line (up to `\n`) |
| `send_buf` | `UI_QUEUE_BYTES` (65,536 B) | outbound JSONL bytes awaiting socket writability |

Per-slot total: `56 + 16 + 512 + 16,385 + 65,536 = 82,505` bytes (`82,512` bytes padded to 8-byte
alignment). Across `UI_MAX_CONN = 4` slots: `4 × 82,512 = 330,048` bytes (`330.05 KB` decimal,
`322.31 KiB` binary).

Shared driver-level memory (outside individual slots, no allocation):

- One `render_buf[UI_OUT_LINE_MAX]` (`65,536` B) shared across all slots because the driver loop is
  single-threaded and renders one message at a time before copying into the slot's `send_buf`.
- Small fixed counters (well under 1 KB) for the admission window (`UI_MAX_OPENS_PER_MIN`), the inbound
  action byte budget (`UI_MAX_ACTION_BYTES_PER_MIN`), and the two deferred `ui.refused` coalescing windows.
- **Total slots + render scratch:** `330,048 + 65,536 = 395,584` bytes (`395.58 KB` decimal,
  `386.31 KiB` binary), smaller than `sock` (~780 KB, `lib/drv/socket/README.md:165`).

## Capacities and overflow behaviour

Every limit is a compile-time constant in static memory (`docs/architecture.md:325-333`).

| Resource | Initial capacity | Basis | When exceeded |
|---|---|---|---|
| Concurrent connections | `UI_MAX_CONN = 4` | Matches `SOCK_CONNECTIONS = 4` (`lib/drv/socket/socket.h:13`) | Accept and immediately close without a slot or `ui.opened`; count in deferred `ui.refused` (reason `1`, `conn_limit`). Never evict an active slot (**Open question 3**) |
| Admission rate limit | `UI_MAX_OPENS_PER_MIN = 12` | Bounds lifecycle churn to `80.64 KB/hour` | Accept and immediately close without a slot or `ui.opened`; count in deferred `ui.refused` (reason `2`, `rate_limit`) (**Open question 3**) |
| Inbound action rate limit | `UI_MAX_ACTION_BYTES_PER_MIN = 65,536` B/min | Counts total stored `ui.action` event bytes (header + fixed + tail); bounds actions to `3.93 MB/hour` | Close offending connection with `ui.closed` reason `9` (`action_rate_limit`) (**Open question 5**) |
| Outbound bytes queued per connection | `UI_QUEUE_BYTES = 65,536` (64 KiB) | Same order as `SOCK_EVENT_BYTES = 65,504` (`lib/drv/socket/socket.h:15`) | Stop queueing new renders and set `stale = 1`; render current state once the socket drains. Does **not** close (**departs from Done-when 4; Open question 2**) |
| Stalled write deadline | `UI_STALL_MS = 10,000` (10 s) | Matches `SOCK_SEND_MS = 10,000` (`lib/drv/socket/socket.h:17`) | Peer accepted 0 bytes for 10 s with pending output: close with `ui.closed` reason `4` (`stalled_write`) |
| Outbound line length (server to client) | `UI_OUT_LINE_MAX = 65,536` (64 KiB, incl. `\n`) | One A2UI message must fit `render_buf` and `send_buf` | Enforced at build time / in view tests; defensive runtime overflow closes with `ui.closed` reason `8` (`render_overflow`) |
| Inbound line length (client to server) | `UI_LINE_MAX = 16,384` (16 KiB, excl. `\n`) | Fits well within `EV_MAX_PAYLOAD_BYTES = 65,504` (`lib/rt/evcontract/evcontract.h:13`); see **Open question 8** | Close with `ui.closed` reason `3` (`line_too_long`); discard the oversized line |
| Open surfaces per connection | `UI_MAX_SURFACES = 16`, ID `UI_SURFACE_ID_MAX = 32` B | Keeps per-slot surface table at 528 B | Enforced by view capacity tests; never silently dropped |
| Driver static memory (slots + `render_buf`) | `395,584 B` (`386.31 KiB`) | Smaller than `sock` (~780 KB, `lib/drv/socket/README.md:165`) | Static allocation checked at build time |

### Worst-case log growth arithmetic (before raw-file framing)

Because JUI resets its reconnect backoff (`failures`) to 250 ms as soon as `connect()` succeeds (JUI
`docs/transport.md`, Unix-domain socket), any server-initiated close can bring a client back every 250 ms
forever. With Decision 6's caps in place:

- `ui.opened` (`48 B`) + `ui.closed` (`56 B`) = `104 B/session × 12/min × 60 min = 74,880 B/hour`
  (`74.88 KB/hour` decimal, `73.125 KiB/hour` binary).
- Deferred `ui.refused` (`48 B`) × `2 reasons × 60 windows/hour = 5,760 B/hour` (`5.76 KB/hour` decimal,
  `5.625 KiB/hour` binary) in steady state.
- **Lifecycle churn subtotal:** `80,640 B/hour` (`80.64 KB/hour` decimal, `78.75 KiB/hour` binary).
- Bounded `ui.action`: `65,536 B/min × 60 min = 3,932,160 B/hour` (`3.93 MB/hour` decimal,
  `3.75 MiB/hour` binary).
- **Total worst case across any number of looping clients:** `80,640 + 3,932,160 = 4,012,800 B/hour`
  (`4.01 MB/hour` decimal, `3.83 MiB/hour` binary), before raw-file framing (`16 B` frame per record,
  `40 B` commit per group; `lib/rt/rawfile/rawfile.h:15`, `:17`).
- Compare to unbounded alternatives:
  - Unbounded 250 ms reconnect loop (no admission window): `4 × 104 = 416 B/s` = `1,497,600 B/hour`
    (`1.50 MB/hour` decimal, `1.43 MiB/hour` binary) *per client* (`5,990,400 B/hour` across 4 clients).
  - Unbounded `ui.action` with one 16 KiB line per admitted session (`720/hour`):
    `720 × 16,432 = 11,831,040 B/hour` (`11.83 MB/hour` decimal, `11.28 MiB/hour` binary) from actions
    alone (`11,911,680 B/hour` total with lifecycle churn).

Note on backpressure and `evhost`:

- If a client stops reading while updates arrive, JUI's backpressure stops reading from the socket (JUI
  `docs/transport.md`, Unix-domain socket). The driver fills `send_buf` up to `UI_QUEUE_BYTES`, marks the
  slot `stale = 1`, skips intermediate commits while stalled, and either resumes with the latest committed
  state when the client reads again or closes with `stalled_write` after `UI_STALL_MS = 10,000`.
- When `evhost` cannot accept an input event (`HELD` / `FULL` or `low_space`), the driver holds the
  pending `ui.action`, `ui.closed`, or `ui.refused` in its `drv_inlet` and stops reading new lines until the
  inlet clears—the same backpressure contract as `lib/drv/socket/README.md:70-78`.
