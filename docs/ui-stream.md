# Design note: a pushed UI stream and the event log

*Issue #271 · status: design note; the outbound path (Decision 2) awaits the owner*

This note decides how a long-lived, bidirectional UI stream fits Simple's rule that every event is stored
(`docs/architecture.md:582-584`). It covers what enters the event log, where screen messages are produced,
what happens on reconnect, per-connection state and capacities, where Done-when 4 is knowingly not met,
accepted local-client log-growth risks, and the open questions left for owner sign-off before
implementation.

Every ruling marked as the lead's default below is **the lead's default for the MVP, pending the owner's
answer**; nothing in this note is owner-approved yet.

## Decisions

1. **Three catalog events are stored** (`ui.opened`, `ui.action`, `ui.closed`), within the 256-byte fixed
   and 64 KB event caps (`lib/rt/evcontract/evcontract.h:11-13`). `ui.rendered` is removed from the catalog.
2. **Option A is the MVP default: derived screens written by the driver with no stored record (lead's default, pending owner sign-off).**
   This departs from `docs/architecture.md:73`, `:585-586`, `:671-672`, and `:745-748`; `#275` is blocked on
   the owner choosing between **Option A** and **Option D** (**Open question 1**).
3. **Every disconnect starts a new session with a full resend** streamed one surface unit at a time using a
   per-slot `open_surfaces` table, resend cursor, and one shared 64 KiB `render_buf` (lead's default, pending
   owner answer).
4. **A full outbound queue marks `stale = 1` instead of closing (lead's default, pending owner answer).**
   A slot closes with reason `4` (`stalled_write`) after `UI_STALL_MS = 10,000` with zero bytes drained, or
   with reason `9` (`stale_timeout`) after `UI_STALE_MS = 60,000` staying `stale`.
5. **No accept past `UI_MAX_CONN = 4`; oversized renders, a 17th surface, and long IDs skip the surface (lead's default, pending owner answer).**
   Extra clients wait in the kernel backlog (no `ui.refused`); skipped surfaces are tracked in a 16-bit
   `skipped_mask`, counted once in `ui.closed.skipped`, and never close the connection. Empty or oversized
   inbound lines close with `ui.closed`.
6. **No admission-rate or action-byte windows in the driver for the MVP.** Mode `0600` on the socket file is
   a requirement placed on `#272` (**Open question 7**); a looping local client of the same user growing the
   log is an accepted risk. Rate limiting moves to a pure policy module only if the socket is opened wider.
7. **Polling is rejected.** A polled 20 KB view at 1 req/s stores `72.00 MB/hour` (`68.66 MiB/hour`) per viewer
   even when nothing changes.

## Open questions

1. **Outbound path: Option A (departure) or Option D (follows the rules)? `#275` is blocked on this choice.**
   - *Option A (lead's default for the MVP, pending owner sign-off):* No render event at all. The driver
     calls a pure render function on selector state after each committed group and writes JSONL surface units
     directly to the socket. **Departure from decided rules:** departs from `docs/architecture.md:73` (one
     driver shape: request event in, I/O, result event out), `:585-586` ("The events of a step are synced to
     it before any reply leaves and before any driver acts"), `:671-672` ("Effects are event-based"), and
     `:745-748` (every driver has one shape, parses nothing, decides nothing). Requires owner sign-off before
     `#275` is built.
   - *Option D (direction that would follow the rules; sketch only — not designed):* A pure view module owns
     the per-connection protocol state as selector state and emits a small send-request event per surface
     unit containing `(connection, surface, sequence, length, hash)` and no bytes. The driver acts only on
     committed send-request events, derives the bytes again with the pure render function, and checks the
     hash before writing. *Costs:* one group of latency per update, and the driver must report queue-full and
     skipped surfaces back as events.
   - *Option B (alternative: store every frame, view module):* Emit every outbound frame as an event, like
     `http.send` (`lib/mod/http/catalog/http_catalog.h:111-118`). *Cost:* every UI update is stored twice
     (the domain fact plus the rendered JSON). For a 20 KB view (20,000 B) sent to 4 viewers at 1 update/s:
     `4 × 20,000 = 80,000 B/s` = `288,000,000 B/hour` (`288.00 MB/hour` decimal, `274.66 MiB/hour` binary),
     before headers and framing.
   - *Option C (alternative, withdrawn as default):* Store one compact `ui.rendered` event `(conn, seq, bytes, sha256)`
     per unit pushed before copying into `send_buf` (`88 B` per changed surface unit: `1.27 MB/hour` for 1
     surface/s × 4 viewers, `20.28 MB/hour` for 16 surfaces/s × 4 viewers). Withdrawn as default because of
     two known defects: (1) **ordering:** the unit's bytes may leave the socket before the `ui.rendered`
     group is synced, against `docs/architecture.md:585-586`; (2) **replay:** replaying from `ui.rendered`
     would need a surface id, a first-send flag, and logged skips, which `ui.rendered` does not have.
2. **Where should diffing open surfaces, the resend cursor, and `stale` live?**
   - The diff against open surfaces, the resend cursor, and `stale` are protocol decisions, and
     `docs/architecture.md:747-748` says a driver decides nothing.
   - *Lead's default for the MVP, pending owner answer:* They live in a pure library function (state and
     free space in, next surface unit out) that the driver calls; the driver holds only buffers and cursors.
   - *Alternative that follows the rule strictly:* A pure view module (`docs/architecture.md:806-807`) that
     emits send-request events (**Open question 1**, Option D).
3. **How are secrets and personal data kept out of `ui.action`?**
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
4. **Confirm the assumed A2UI server-to-client message names in `#274`.**
   - This note assumes `createSurface`, `updateComponents`, `updateDataModel`, and `deleteSurface`. The
     quoted JUI text below names only `createSurface` and `surface_delete`; exact message names and wire
     format belong to `#274` and must be confirmed against JUI.
5. **What is the final inbound line-length cap (`UI_LINE_MAX`)?**
   - This note sketches `16,384` bytes (16 KiB) for `ui.action`, well under `EV_MAX_PAYLOAD_BYTES`
     (`65,504` bytes, `lib/rt/evcontract/evcontract.h:13`). Raising it up to `65,488` bytes (`65,504 - 16`)
     allows larger client messages at the cost of larger per-slot static read buffers and a larger inlet
     `held` buffer.
6. **How should `ui.closed` interact with `wait_kinds` / deferred closes?**
   - For HTTP, `lib/drv/socket/README.md:104-116` allows `http.closed` to wait for the next committed group
     (or at most 1 s). Whether `ui.closed` should also use `evhost_config.wait_kinds` or commit
     immediately affects group-commit latency and log size under reconnect churn.
7. **Where does the Unix socket listener live, and how does `#272` set mode `0600`?**
   - Setting the socket file's mode to `0600` (and relying on its directory's mode) is a **requirement
     placed on `#272`**, not an assumption; JUI relies solely on the socket file's mode and its directory's
     mode for access control (JUI `docs/transport.md`, Unix-domain socket). Today's `lib/drv/socket` binds a
     TCP `plis_t` loopback listener for plain HTTP (`lib/drv/socket/socket.h:42-44`); whether `AF_UNIX`
     extends `plis_t` or lives in a separate UI stream driver is not settled here.
8. **Who owns the caller identity on `ui.action`?**
   - `docs/architecture.md:367-369` puts caller identity in the request payload and leaves open whether
     every chain's first event must carry it (`docs/architecture.md:998-999`). For a local `0600`
     Unix socket, the client sends no credential on the wire (JUI `docs/transport.md`, Unix-domain socket).
     Whether `ui.action` carries a local-owner tag, peer credentials (`SO_PEERCRED`), or nothing is open.
9. **Does JUI accept a second `createSurface` for an already-open surface inside the same session?**
   - Decision 3 avoids this question by tracking open surface IDs per slot and sending `createSurface` only
     on the first send for a surface in a session. If a future change wants to drop that per-slot table and
     re-send `createSurface` mid-session, JUI's duplicate-`createSurface` behaviour must be verified or
     specified first.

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
- Because JUI resets `failures` to `0` on every successful `connect()`, any server-caused close loops the
  client every 250 ms instead of backing off. Therefore, under the lead's default for the MVP (pending the
  owner's answer), the server never accepts and immediately closes at `UI_MAX_CONN`, and never closes a
  connection for a render that does not fit, a 17th surface, or a surface id over 32 bytes.
- Backlog behaviour: the existing `PLIS_MAX_CONN` behaviour (`lib/io/posix_listen/posix_listen.h:84-85`,
  `:156`), where accept returns `PLIS_AGAIN` with no seam call when all slots are in use, is a **TCP
  listener's** behaviour. Its `AF_UNIX` equivalent (`connect()` succeeds while the backlog has room, and
  fails with `EAGAIN` when full) is **to be pinned by `#272`'s real-socket tests**.

## What is stored: catalog entries

Today's event contract caps the event header at 32 bytes (`EV_HEAD_BYTES`), the fixed struct at 256 bytes
(`EV_MAX_FIXED_BYTES`), and the total event at 65,536 bytes (`EV_MAX_EVENT_BYTES`, leaving
`EV_MAX_PAYLOAD_BYTES = 65,504` bytes for fixed part plus variable tail) (`lib/rt/evcontract/evcontract.h:9-13`).
Catalog entries are little-endian, fixed-width C structs with explicit padding and no pointers, followed
by at most one variable tail (`docs/architecture.md:435-441`).

Three events enter the log for a UI stream under Option A (shaped after
`lib/mod/http/catalog/http_catalog.h:104-109`, with no catalog lock file or kind numbers assigned yet).
Nothing is refused at `UI_MAX_CONN`, so there is no `ui.refused` entry. `ui.rendered` is not in the
catalog (**Open question 1**).

| Entry | Fixed part | Tail (max) | Max total event (`+ 32 B` head) |
|---|---|---|---|
| `ui.opened` | 16 bytes | none | 48 bytes |
| `ui.action` | 16 bytes | bytes, 16,384 bytes | 16,432 bytes |
| `ui.closed` | 24 bytes | none | 56 bytes |

All three are well within the 256-byte fixed-part limit and the 64 KB event limit.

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
the line-length cap. Secrets and personal data are governed by **Open question 3**; because the driver
parses nothing, any rule against secrets binds the screens (views) that define actions.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | `u64` | connection identifier |
| 8 | `bytes` | `u32`, `1..16384` | length of the line in the tail (without trailing `\n`) |
| 12 | `reserved` | `u32` | zero |

Tail: **bytes as received** (up to `UI_LINE_MAX = 16,384` bytes, excluding the trailing `\n`; see
**Open question 5**). The driver parses nothing and does not guarantee UTF-8 or valid JSON; the consuming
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
| 20 | `reason` | `u8`, `1..9` | `1` peer gone, `2` send failed, `3` line too long, `4` stalled write (`UI_STALL_MS`), `5` server stop, `6` unknown (reserved), `7` bad frame (empty line), `8` render overflow (reserved), `9` stale timeout (`UI_STALE_MS`) |
| 21 | `skipped` | `u8`, `0..255` | saturating count of surfaces skipped for the rest of the session (unit too large, 17th surface, or surface id over 32 bytes), counted once per surface via `skipped_mask` |
| 22 | `reserved` | `u8[2]` | zero |

No tail. Fixed size stays 24 bytes (`56` bytes total with the 32-byte event header). `unknown` (`6`) and
`render overflow` (`8`) are reserved and never written by the driver, mirroring `HTTP_CLOSED_UNKNOWN`
(`lib/drv/socket/README.md:79-82`). Reason `9` (`stale_timeout`) is appended so that the 60 s stale
deadline (`UI_STALE_MS`) is distinct from the 10 s zero-drain stall (`UI_STALL_MS`, reason `4`) while
keeping all existing reason values unchanged.

Note: in `lib/drv/socket/src/socket_close.c`, `push_closed` (`:27-34`) and `sock_close` (`:99-102`)
always emit `http.closed`, whereas `sock_drop` (`:104-107`) closes and frees a slot with no notice—used
for connections that never pushed a request event (`lib/drv/socket/README.md:32-34`). Because `ui.opened`
is pushed on accept, every accepted UI stream connection gets both `ui.opened` and `ui.closed` (except
on a process crash, where restart treats every connection of the old start as closed, matching
`lib/drv/socket/README.md:109-112,150-152`).

## Where screen messages are made

The lead's default for the MVP, pending owner sign-off (**Open questions 1 and 2**), is **Option A**:
derived screens written by the driver with no stored record. A pure library function takes selector state,
the slot's cursors/`open_surfaces`, and `send_buf` free space, and outputs the next surface unit.

- **Departure from decided rules.** Option A departs plainly from:
  - `docs/architecture.md:73` ("Drivers: One shape: a request event in, I/O, a result event out. No parsing and no decisions | Decided"),
  - `docs/architecture.md:585-586` ("The events of a step are synced to it before any reply leaves and before any driver acts"),
  - `docs/architecture.md:671-672` ("Effects are event-based. A module emits a request; a driver performs it; the result comes back as an event"), and
  - `docs/architecture.md:745-748` ("Every driver has one shape... A driver parses nothing and decides nothing").
  It needs the owner's sign-off before `#275` is built. `#275` is blocked on the owner choosing between
  **Option A** and **Option D** (**Open question 1**).
- **The unit of sending is one surface, not one message.** For a surface, the pure library function renders
  its lines back to back into `render_buf`: `createSurface` on the first send in a session, then
  `updateComponents`, then `updateDataModel` (or a single `deleteSurface` line when the surface went away).
  The whole unit must fit `UI_OUT_LINE_MAX` (64 KiB, `65,536` bytes) in total. A unit is queued whole or
  not at all, so the components and data model of a surface always come from the same committed group.
- **No stored render event.** Under Option A, nothing is pushed to the inlet per unit; the driver copies
  the unit into `send_buf` if it fits and writes it as the socket becomes writable. Existing read-only
  selector callbacks in `rootserve`—`rows_of` for `endpoints.table`
  (`lib/drv/rootserve/src/rootserve_drivers.c:19-23`, wired at `:58`), `root_keys_of` (`:8-11`), and
  `pace_of` (`:13-17`)—are only a weak precedent because the edge uses them to frame *incoming* requests,
  not to produce outbound writes.
- **Direction that follows the rules (Option D, sketch only — not designed).** A pure view module owns the
  per-connection protocol state as selector state and emits a small send-request event per surface unit
  (`connection`, `surface`, `sequence`, `length`, `hash`; no bytes). The driver acts only on committed
  send-request events, derives the bytes again with the pure render function, and checks the hash. Costs:
  one group of latency per update, and the driver must report queue-full and skipped surfaces back as
  events.
- **Storage comparison.** Option B—a view module (`docs/architecture.md:806-807`) that emits every outbound
  screen message as an event—stores every rendered UI frame in the raw event file
  (`docs/architecture.md:582-584`). Pushing a 20 KB view to 4 viewers at 1 update/s writes `80,000 B/s` =
  `288,000,000 B/hour` (`288.00 MB/hour` decimal, `274.66 MiB/hour` binary) of derived output on top of the
  input events. Option A stores `0 B` per update for derived outbound bytes.
- **Determinism.** The pure library function reads only selector state folded from the stored log
  (`docs/architecture.md:201-211`, `:375-391`), plus the slot's cursors and free space—never clocks,
  globals, or I/O.

### Per-surface guarantee and replay test

Every committed group in the raw event file ends in a 40-byte `RAWFILE_COMMIT` record
(`lib/rt/rawfile/rawfile.h:17`, `:35`), so group boundaries are in the log.

Because the driver sends one surface unit at a time using unlogged runtime state (`open_surfaces`,
`resend_surface`, `skipped_mask`, `stale`, `send_buf`, and socket drain speed), **whole-screen atomicity is
not guaranteed**: when `send_buf` fills mid-update or mid-resend, surface A may reflect a newer committed
group than surface B until the slot drains and catches up.

- **Guarantee (per surface, atomic and monotonic):** within one open session, each surface the client holds
  equals the pure render of that surface at one committed group `g_s` between `ui.opened` and `ui.closed`,
  with its components and data model together from that same group, and `g_s` never decreases for surface
  `s` (`g_{s,1} <= g_{s,2} <= ...`). A `deleteSurface` unit for `s` corresponds to a committed group
  `g_s >= g_{s,prev}` where `s` is absent. No duplicate `createSurface` is emitted for an already-open
  surface.
- **Replay test (requires the captured client stream together with the log, not the log alone):**
  Using a simulated host and listener as in `lib/drv/socket/README.md:194-212` and
  `apps/demo/root/README.md:13-15`:
  1. Run a scripted sequence of inputs (`ui.opened`, `ui.action` lines, domain events, slow-reader
     backpressure, mid-resend commits, stalled writes, stale-timeout closes, skipped surfaces, and
     disconnects) against the live host with the UI stream driver attached. Capture the exact byte stream
     delivered to each simulated client connection up to disconnect/EOF.
  2. Read **both** the recorded raw event file and the captured client byte stream. Replay the log through
     selectors alone (`docs/architecture.md:387-390`), stopping at each `RAWFILE_COMMIT` record. At every
     committed group boundary `g`, compute the pure render unit of each present surface `s`.
  3. For each connection (bounded by its `ui.opened` group `g_open` and `ui.closed` group `g_close`),
     start with an empty client surface model and apply each captured complete surface unit in order:
     - **Per unit (monotonic check):** each captured complete unit for surface `s` equals the pure render
       of `s` at some committed group `g` with `g_s_prev <= g <= g_close`—never an older group than the
       previous unit of `s` (components and data model together; `createSurface` only when `s` is not
       already open; `deleteSurface` only when `s` is open and absent in `g`).
     - **Convergence at a quiet, drained end:** when the script ends with the socket drained and `stale`
       clear, every surface of the last committed group is either equal in the client model or absent, and
       the number absent equals `ui.closed.skipped` (when `ui.closed.skipped < 255`).
     - Any partial trailing unit cut by close is a byte prefix of a unit rendered for some surface at a
       committed group `g <= g_close`.
     - `ui.closed.sent` equals the exact total bytes accepted by the socket.
     Any divergence fails the test. The test does *not* require all open surfaces to match the same group
     simultaneously mid-session.

## Reconnect and per-connection state

Because JUI closes all surfaces on disconnect and opens a new session with no resume state (JUI
`docs/transport.md`, Unix-domain socket), the protocol keeps no state across disconnects. Inside one open
session, this note **assumes** the A2UI server-to-client message types `createSurface`, `updateComponents`,
`updateDataModel`, and `deleteSurface` (only `createSurface` and `surface_delete` appear in the quoted JUI
text; `#274` must confirm all four names and their wire fields against JUI—**Open question 4**):

1. **On connect (`ui.opened`):** the driver allocates a free slot, pushes `ui.opened`, sets `needs_sync = 1`
   (distinct from `last_version == 0`, which can be a real selector version), resets `resend_surface = 0`,
   clears `skipped_mask = 0` and `skipped = 0`, and once `ui.opened` commits calls the pure library function
   to produce the initial full resend one surface unit at a time into the shared `render_buf`:
   `createSurface` + `updateComponents` + `updateDataModel` back to back. Each unit is copied whole into
   `send_buf` (recording the surface ID in `open_surfaces`) only if it fits; otherwise nothing is copied.
   - *If selector state changes mid-resend:* already-sent surfaces reflect the earlier group and remaining
     surfaces reflect the newer group; once `needs_sync` clears, normal updates bring any changed or
     removed surface up to date. Each surface's unit is still atomic and monotonic.
2. **On subsequent selector updates inside the same open session:** the driver calls the pure library
   function with the selector state, the slot's cursors/`open_surfaces`/`skipped_mask`, and `send_buf` free
   space. The function chooses the next surface unit: `createSurface` + `updateComponents` +
   `updateDataModel` for a new surface, `updateComponents` + `updateDataModel` for an already-open surface,
   or `deleteSurface` for a removed surface.
   - *Skipped surfaces (lead's default, pending owner answer):* if a surface's unit exceeds
     `UI_OUT_LINE_MAX`, would be a 17th open surface, or has a surface id over 32 bytes, the pure function
     sets its bit in `skipped_mask`, so it stays skipped for the rest of the session and is counted once in
     the slot's saturating `u8 skipped` count (reported in `ui.closed`). It never closes the connection.
   - *Full `send_buf` (lead's default, Decision 4):* if `send_buf` cannot accept the unit, the driver
     discards `render_buf`, marks `stale = 1` (recording `stale_since_ms` when transitioning from `0` to
     `1`), and calls the pure function again against the latest committed state once the socket drains.
3. **On disconnect (`ui.closed`):** the driver closes the socket, records `drop_bytes = read_len` and
   `skipped`, zeroes the slot's buffers, `open_surfaces` table, and `skipped_mask` (matching
   `lib/drv/socket/README.md:165-167`), pushes `ui.closed`, and frees the slot. No surface state is retained
   for the closed connection.

What the server holds per connection (all static memory inside the driver struct, no allocation,
matching `lib/drv/socket/socket.h:53-77`):

| Field | Size / type | Purpose |
|---|---|---|
| `conn` | `uint64_t` (8 B) | `starts << 32 | counter` |
| `last_version` | `uint64_t` (8 B) | selector version last rendered for this slot |
| `sent` | `uint64_t` (8 B) | total bytes accepted by the socket (reported in `ui.closed`) |
| `last_drain_ms` | `uint64_t` (8 B) | monotonic timestamp of the last byte accepted by the socket (`UI_STALL_MS`) |
| `stale_since_ms` | `uint64_t` (8 B) | monotonic timestamp when `stale` became `1` (`UI_STALE_MS`) |
| `read_len`, `send_len`, `send_off` | `uint32_t` × 3 (12 B) | buffer cursors |
| `skipped_mask` | `uint16_t` (2 B) | 16-bit map by surface index; a skipped surface stays skipped for the session and is counted once in `ui.closed.skipped` |
| `surface_count` | `uint8_t` (1 B) | number of open surfaces tracked in this session (`0..UI_MAX_SURFACES`) |
| `needs_sync` | `uint8_t` (1 B) | `1` until the initial full resend completes (distinct from `last_version == 0`) |
| `stale` | `uint8_t` (1 B) | `1` when `send_buf` filled and intermediate groups were skipped |
| `phase` | `uint8_t` (1 B) | `FREE`, `OPEN`, `PENDING_CLOSE`, `NOTICE` (deferred `ui.closed` while inlet holds) |
| `resend_surface` | `uint8_t` (1 B) | next surface index during an in-progress full resend (`0..UI_MAX_SURFACES - 1`) |
| `skipped` | `uint8_t` (1 B) | saturating count of surfaces skipped in this session (reported in `ui.closed`) |
| `reserved` | `uint8_t[4]` (4 B) | zero padding for 8-byte alignment |
| `open_surface_lens` | `uint8_t[UI_MAX_SURFACES]` (16 B) | byte length of each tracked surface ID |
| `open_surfaces` | `uint8_t[UI_MAX_SURFACES][UI_SURFACE_ID_MAX]` (512 B) | surface IDs currently open in this session |
| `read_buf` | `UI_LINE_MAX + 1` (16,385 B) | incomplete inbound line (up to `\n`) |
| `send_buf` | `UI_QUEUE_BYTES` (65,536 B) | outbound JSONL bytes awaiting socket writability |

Per-slot total: `64 + 16 + 512 + 16,385 + 65,536 = 82,513` bytes (`82,520` bytes padded to 8-byte
alignment). Across `UI_MAX_CONN = 4` slots: `4 × 82,520 = 330,080` bytes (`330.08 KB` decimal,
`322.34 KiB` binary).

Shared driver-level memory (outside individual slots, no allocation):

- One `render_buf[UI_OUT_LINE_MAX]` (`65,536` B) shared across all slots because the driver loop is
  single-threaded and renders one surface unit at a time before copying into the slot's `send_buf`.
- One inlet `held` buffer (`16,432` B, sized for at least one maximum `ui.action` event: 32 B head + 16 B
  fixed + 16,384 B tail).
- There are no `ui.refused` counters, admission-rate windows, or action-byte windows in the driver for the
  MVP (Decisions 5 and 6).
- **Total slots + `render_buf` + inlet `held`:** `330,080 + 65,536 + 16,432 = 412,048` bytes
  (`412.05 KB` decimal, `402.39 KiB` binary). On equal terms, `sock` holds ~780 KB
  (`lib/drv/socket/README.md:165`), which already includes its `held`, `event`, and `keep` buffers
  (`lib/drv/socket/socket.h:70-72`).

## Capacities and overflow behaviour

Every limit is a compile-time constant in static memory (`docs/architecture.md:325-333`).

| Resource | Initial capacity | Basis | When exceeded |
|---|---|---|---|
| Concurrent connections | `UI_MAX_CONN = 4` | Matches `SOCK_CONNECTIONS = 4` (`lib/drv/socket/socket.h:13`) and `PLIS_MAX_CONN` (`lib/io/posix_listen/posix_listen.h:156`) | Do not accept (`PLIS_AGAIN`, no seam call for TCP `plis_t` at `lib/io/posix_listen/posix_listen.h:84-85`; `AF_UNIX` behaviour to be pinned by `#272`'s real-socket tests); further clients wait in the kernel backlog until a slot frees. No `ui.refused` event |
| Outbound bytes queued per connection | `UI_QUEUE_BYTES = 65,536` (64 KiB) | Same order as `SOCK_EVENT_BYTES = 65,504` (`lib/drv/socket/socket.h:15`) | Drop unit and set `stale = 1`; re-evaluate once the socket drains. Does **not** close (**lead's default**, Decision 4; see **Where Done-when 4 is knowingly not met**) |
| Stalled write deadline (zero drain) | `UI_STALL_MS = 10,000` (10 s) | Matches `SOCK_SEND_MS = 10,000` (`lib/drv/socket/socket.h:17`) | Peer accepted 0 bytes for 10 s with pending output: close with `ui.closed` reason `4` (`stalled_write`) |
| Stale deadline (never catches up) | `UI_STALE_MS = 60,000` (60 s) | Bounds slow readers that drain slowly without ever clearing `stale` | Slot stayed `stale` for 60 s (`stale_since_ms`): close with `ui.closed` reason `9` (`stale_timeout`). Client retries after 250 ms |
| Outbound surface unit length (server to client) | `UI_OUT_LINE_MAX = 65,536` (64 KiB, all lines incl. `\n`) | One surface unit must fit `render_buf` and `send_buf` | Enforced at build time / in view tests; at runtime, mark bit in `skipped_mask`, skip surface for the rest of the session, and count once in `ui.closed.skipped` (never close; reason `8` is reserved) |
| Inbound line length (client to server) | `UI_LINE_MAX = 16,384` (16 KiB, excl. `\n`) | Fits well within `EV_MAX_PAYLOAD_BYTES = 65,504` (`lib/rt/evcontract/evcontract.h:13`); see **Open question 5** | Close with `ui.closed` reason `3` (`line_too_long`); discard the oversized line |
| Open surfaces per connection | `UI_MAX_SURFACES = 16`, ID `UI_SURFACE_ID_MAX = 32` B | Keeps per-slot surface table at 528 B | Enforced by build-time view tests; at runtime, mark bit in `skipped_mask`, skip a 17th surface or an ID over 32 bytes for the rest of the session, and count once in `ui.closed.skipped` (never close) |
| Driver static memory (slots + `render_buf` + `held`) | `412,048 B` (`402.39 KiB`) | Compared on equal terms with `sock` (~780 KB incl. `held`, `event`, `keep`; `lib/drv/socket/socket.h:70-72`, `lib/drv/socket/README.md:165`) | Static allocation checked at build time |

### Where Done-when 4 is knowingly not met

Done-when 4 asks that every overflow close with a reason event and never lose data silently. Under the
lead's MVP defaults (pending owner answer), three places knowingly do not meet it:

1. **Full outbound queue:** the unit is dropped and `stale = 1` is set, with no close and no event.
2. **Skipped surfaces:** an oversized unit, a 17th surface, or a surface id over 32 bytes is skipped with no
   per-skip event; the count appears only in `ui.closed.skipped` at close and is lost on a crash.
3. **A fifth client:** its `connect()` succeeds into the kernel listen backlog and waits with an empty
   window and no event until a slot frees.

Every remaining close (`line_too_long`, `bad_frame` / empty line, `stalled_write`, `stale_timeout`) makes
the JUI client retry after 250 ms; that is accepted for a mode `0600` socket.

### Accepted log-growth risks and steady-state figures (before raw-file framing)

For the MVP, the driver holds **no admission-rate window and no action-byte window** (Decision 6). Because
mode `0600` on the Unix socket file is required of `#272` (**Open question 7**), only processes of the same
user can connect; the accepted risk is that a looping local client of that user grows the log.

Because the server never accepts-and-closes at `UI_MAX_CONN` and never closes on oversized renders, a 17th
surface, or long surface IDs (Decision 5), a 250 ms reconnect loop is only **client-caused** (or follows a
`line_too_long`, `bad_frame`, `UI_STALL_MS`, or `UI_STALE_MS` close). Before raw-file framing (`16 B` frame
per record, `40 B` commit per group; `lib/rt/rawfile/rawfile.h:15`, `:17`), under **Option A** (no
`ui.rendered`):

- **Full resend per session (up to 16 surfaces):** `0 B` logged for the rendered surface units (only
  `ui.opened` `48 B` on connect and `ui.closed` `56 B` on disconnect).
- **Per update under Option A:** `0 B` logged for derived outbound screen bytes (only domain events that
  changed selector state are stored).
- **Accepted risk — 250 ms reconnect loop (client-caused, no admission window):** `ui.opened` (`48 B`) +
  `ui.closed` (`56 B`) = `104 B/session × 4/s = 416 B/s` = `1,497,600 B/hour` (`1.50 MB/hour` decimal,
  `1.43 MiB/hour` binary) *per client* (`5,990,400 B/hour` = `5.99 MB/hour` decimal, `5.71 MiB/hour`
  binary across 4 clients).
- **Accepted risk — `ui.action` loop (no action-byte window):** each max-size `ui.action` event is
  `16,432 B` (32 B head + 16 B fixed + 16,384 B tail). A single long-lived connection sending continuously
  is unbounded; at 1 max-size action/s it stores `59,155,200 B/hour` (`59.16 MB/hour` decimal,
  `56.41 MiB/hour` binary) *per client*, and a looping client sending one max-size line per 250 ms session
  stores `4 × 16,432 = 65,728 B/s` = `236,620,800 B/hour` (`236.62 MB/hour` decimal, `225.66 MiB/hour`
  binary) *per client* from `ui.action` alone (before the `1,497,600 B/hour` of `ui.opened` and `ui.closed`).

### Later, if the socket is ever opened wider

If the UI stream socket is ever exposed beyond same-user mode `0600`, admission-rate and inbound action-byte
limits belong in a **pure policy module** (not in the driver), keeping the driver free of policy decisions
(`docs/architecture.md:747-748`, `:327-330`): the driver emits a connection-attempt or action event into
the pure module, which decides whether to admit, refuse, or close and emits the decision event back to the
driver.

Note on backpressure and `evhost`:

- If a client stops reading while updates arrive, JUI's backpressure stops reading from the socket (JUI
  `docs/transport.md`, Unix-domain socket). The driver fills `send_buf` up to `UI_QUEUE_BYTES`, marks the
  slot `stale = 1` (recording `stale_since_ms`), skips intermediate commits, and either resumes with the
  latest committed state when the client reads again or closes with `stalled_write` (reason `4`) after
  `UI_STALL_MS = 10,000` (zero bytes drained) or `stale_timeout` (reason `9`) after `UI_STALE_MS = 60,000`
  (still `stale`).
- When `evhost` cannot accept an input event (`HELD` / `FULL` or `low_space`), the driver holds the
  pending `ui.action` or `ui.closed` in its `drv_inlet` (`held` buffer) and stops reading new lines until
  the inlet clears—the same backpressure contract as `lib/drv/socket/README.md:70-78`.

## Wire

This section fixes the byte-level A2UI v1.0 wire framing between Simple and JUI's Linux client over the
Unix-domain socket (`#274`, matching JUI main at commit `68076fd9`, merged as JUI `#619` for `#598`).
The framing codec lives in `lib/fmt/a2uiwire`. It has no line/stream framer: splitting the byte stream
into lines, discarding over-long lines, and resynchronising after a bad line are the driver's job
(`read_buf`, `#272`).

### Fixed by JUI (not changed here)

From JUI's `docs/transport.md` and `docs/limits.md`:

- **Framing:** Raw JSON lines (JSONL) in both directions on a single `AF_UNIX` `SOCK_STREAM` connection at
  an absolute `PATH` (at most 107 bytes), **not** HTTP/1.1 streaming. There is no name resolution, no
  handshake, and no HTTP head; once connected, `state` becomes `open`.
- **Server to client:** UTF-8 JSONL, one A2UI message per line ending in `\n`, fed into the protocol as
  bytes arrive (JUI's tokenizer accepts JSON whitespace; Simple chooses compact output below).
- **Client to server:** On the same connection, each JSON line the protocol produces (`action`, `error`,
  `rendererFunctionResponse`, `callAgentFunction`, and the `sendDataModel` wrapper) is written as is,
  one line ending in `\n`.
- **End of a connection:** There is no close frame and no clean end over `unix:`. The server closing the
  connection (EOF) or any socket error is a disconnect, whether at a line boundary or inside a line. JUI
  discards a cut line (`protocol_discard`), emits `surface_delete` for every open surface of the old
  session, applies backoff (250 ms doubling up to 8 s), and treats the next connection as a new A2UI
  session.
- **Access control:** JUI does not check the server's identity. Access is controlled solely by the socket
  file's mode (for example `0600`) and its directory's mode.
- **JUI's limits:** JUI's inbound tokenizer streams with no text-size cap. JUI's outbound outbox is
  `protocol_json_outbox_bytes = 16,384` bytes, so any line JUI sends to Simple is at most 16,384 bytes
  including its trailing `\n` (at most 16,383 content bytes).

### Simple's choices (decided)

- **Compact JSON (no spaces):** Simple emits compact UTF-8 JSON with no spaces and exactly one trailing
  `\n`. Caller-supplied JSON fragments (`components`, `value`) are read by `jpull` and re-emitted token
  by token through `lib/fmt/jw` (never pasted), so raw newlines cannot appear inside a message.
- **Inbound maximum line length:** `A2UI_MAX_INBOUND_LINE = 16,384` content bytes **excluding** the
  trailing `\n`, equal to `UI_LINE_MAX`. One trailing `\n` is stripped first, so the verdict is identical
  with or without it at the boundary. This accepts every line JUI can send (at most 16,383 content bytes).
- **Outbound maximum line length:** `A2UI_MAX_OUTBOUND_LINE = 65,536` bytes (64 KiB) including the
  trailing `\n`. `UI_OUT_LINE_MAX` bounds a whole surface unit (all lines together), so a single line can
  use the whole unit budget. Any line over 65,536 bytes is refused whole, never cut.
- **Malformed inbound lines and connection lifetime:** A2UI v1.0 gives the server no message kind for
  "your line was bad" (the server sends only `createSurface`, `updateComponents`, `updateDataModel`, and
  `deleteSurface`). A malformed but validly framed inbound line therefore receives **no reply on the
  wire**, produces a local typed refusal (`a2ui_in_reason_t`), and **leaves the connection open**. Only
  empty and over-long lines close the connection under Decision 5 (enforced by the driver; the library's
  `A2UI_REASON_EMPTY` and `A2UI_REASON_TOO_LONG` are defensive). By contrast, JUI answers a server line
  with an unknown key with its own error line
  (`{"version":"1.0","error":{"code":"VALIDATION_FAILED","path":"/bogus","message":"Unknown message key"}}`).
- **Version, timestamp, and context:** `"version"` must be exactly `"1.0"` both inbound (else
  `A2UI_REASON_BAD_VERSION`) and outbound (else `A2UI_OUT_BAD_ARG`). `timestamp` is opaque text, at most 63 bytes (JUI writes 24, at most 29).
  `context` is any JSON object.
- **Unknown keys:** Unknown top-level keys are refused (`A2UI_REASON_UNKNOWN_KIND`). Duplicate top-level
  kind keys are refused (`A2UI_REASON_BAD_JSON`). Unknown members inside `action` or `error` are skipped.
- **Field capacities:**
  - `version`: 31 bytes (`A2UI_VERSION_CAP = 32`, Simple's own cap; must be `"1.0"`).
  - `name`: 255 bytes (`A2UI_NAME_CAP = 256`, Simple's own cap).
  - `surfaceId`, `sourceComponentId`: 255 bytes each (`A2UI_SURFACE_CAP = A2UI_COMPONENT_CAP = 256`, JUI's caps).
  - `timestamp`: opaque text, at most 63 bytes (JUI writes 24, at most 29) (`A2UI_TIMESTAMP_CAP = 64`, Simple's own cap).
  - `code`: at most 63 bytes (JUI's codes are at most 24) (`A2UI_CODE_CAP = 64`, Simple's own cap).
  - error `path`: 256 bytes (`A2UI_PATH_CAP = 257`, JUI's cap); over-long values are truncated at a UTF-8 boundary
    and flagged (`path_truncated = true`) rather than refusing the error line.
  - error `message`: 255 bytes (`A2UI_MESSAGE_CAP = 256`, Simple's own cap); over-long values are truncated at a UTF-8
    boundary and flagged (`message_truncated = true`) rather than refusing the error line.
  - Embedded `\u0000` in strict string/identifier fields (`version`, `name`, `surfaceId`,
    `sourceComponentId`, `timestamp`, `code`) is refused with `A2UI_REASON_BAD_FIELD`.
- **Inbound message kinds (complete list from JUI `docs/transport.md`):**
  - `action` (`A2UI_IN_ACTION`): `"version":"1.0"` and `"action"` with string fields `"name"`,
    `"surfaceId"`, `"sourceComponentId"`, `"timestamp"`, optional object `"context"`, optional
    `"userMessage"`, and optional `"metadata"`. `context`, `userMessage`, and `metadata` are exposed as
    raw byte spans (`a2ui_span_t`) into the line, unparsed.
  - `error` (`A2UI_IN_ERROR`): `"version":"1.0"` and `"error"` with string fields `"code"` and
    `"message"`, and optional string fields `"surfaceId"` and `"path"` (codes seen in JUI tests include
    `VALIDATION_FAILED`, `INTEGRITY_ERROR`, `EXECUTION_ERROR`, `RECURSION_LIMIT_EXCEEDED`, and
    `UNALLOWED_CHILD`).
  - `rendererFunctionResponse` (`A2UI_IN_RENDERER_FUNCTION_RESPONSE`): `"version":"1.0"` and
    `"rendererFunctionResponse"`; validated as JSON/UTF-8 and exposed via `raw_line`, not parsed further.
  - `callAgentFunction` (`A2UI_IN_CALL_AGENT_FUNCTION`): `"version":"1.0"` and `"callAgentFunction"`;
    validated as JSON/UTF-8 and exposed via `raw_line`, not parsed further.
  - `sendDataModel` wrapper (`A2UI_IN_DATA_MODEL_WRAPPER`): `{"message": M, "metadata":
    {"a2uiRendererDataModel": ...}}` (no top-level `"version"`); validated as JSON/UTF-8 and exposed via
    `raw_line`, not parsed further. When JUI's `sendDataModel` is on for any open surface, every action
    (and every other client line except unwrapped error reports) arrives inside the `sendDataModel` wrapper
    and is returned as `A2UI_IN_DATA_MODEL_WRAPPER` with its raw line; this library does not decode the
    wrapped action; the skeleton does not turn `sendDataModel` on.
- **Outbound message kinds:** Every outbound line carries `"version":"1.0"` and exactly one of:
  `createSurface`, `updateComponents`, `updateDataModel`, or `deleteSurface`.
- **Static memory:** Measured with `sizeof` on x86-64 Linux, `a2ui_scratch_t` is `16,624 B` and
  `a2ui_out_scratch_t` is `65,928 B`, raising the design note's driver static-memory total from
  `412,048 B` (`402.39 KiB`) to `494,600 B` (`483.01 KiB`).

### Byte-level fixtures

One short skeleton session (with one `add` action) is checked in under `lib/fmt/a2uiwire/tests/` with the
two directions kept apart so JUI (`#598`) and Simple can test against the exact same bytes:

- `lib/fmt/a2uiwire/tests/session.server.jsonl` — `createSurface`, `updateComponents`, initial
  `updateDataModel` (`{"count":0}`), and incremented `updateDataModel` (`path: "/count"`, `value: 1`).
- `lib/fmt/a2uiwire/tests/session.client.jsonl` — one `add` action line for `surfaceId: "skeleton"`,
  `sourceComponentId: "add_button"`, `timestamp: "1970-01-01T00:00:01.000Z"`, `context: {}`.

## Implementation (#275)

#275 implements this note as Option A: the driver renders from selector state with a pure function and writes
A2UI lines to the socket; it stores `ui.opened`, `ui.action` and `ui.closed` but **no record per outbound
frame**. This is a recorded departure from the rule in `docs/architecture.md` that effects are event-based.
Option D (an event per send request) is later work.

| Part | Where |
|---|---|
| Catalog `ui` (the three events, ranges, lock) | `lib/mod/ui/catalog` |
| Pure screens: full, diff, delete + full, skip | `lib/view/uiscreens` |
| Driver: socket, slots, inlet, queue, deadlines | `lib/drv/uistream` |
| Simulated app, end-to-end and crash tests | `lib/sim/hostsim/tests/stream*`, `hostsim_stream_test.c` |

How it differs from the sketch above:

- An app turns the stream on with one custom row in its root driver table (#264); there is no new endpoint
  kind and no setting. `clubd` does not turn it on yet.
- The driver cannot use `lib/view` (borders), so it draws through a screens port (`REFRESH`, `NEXT`, `RESET`,
  `SKIPPED`); the app maps it onto `uiscreens`.
- Refresh happens when the event file's synced end moves. The first full unit of a session is drawn from the
  latest synced state, which can precede that session's own `ui.opened`; two groups can merge into one diff.
- The driver polls every 50 ms (no wait port until #266).
- Root has no stop hook for a custom row: a stop or crash writes no `ui.closed` (reason `5` stays unwritten)
  and leaves the socket file stale; the next start replaces it. Readers treat sessions of an older `starts` as
  closed.
- A stale slot that catches up gets delete + full, not a diff. Reasons `6` and `8` stay reserved.

Replay reproduces every stored event, every fold and therefore every render; it cannot reproduce which units
were sent, delayed or skipped, or how bytes were split across writes (`ui.closed.sent` and `.skipped` are the
only traces).
