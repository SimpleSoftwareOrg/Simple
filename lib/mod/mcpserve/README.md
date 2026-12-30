# mcpserve

`mcpserve.serve` is Front's generic pure module that serves MCP. It reads each request the edge admitted as
`http.received`, answers `initialize`, `tools/list` and every other non-call at once from the endpoint table, turns a
`tools/call` into a call envelope for the subsystem that owns the tool, parks a call whose caller is not yet in the
people list and asks the directory, and keeps each call's seconds left. What a client sees is today's answer, byte for
byte (the comparison is part of the task's proof). `plan/wave5/host.md` sections 3.5, 3.6, 3.11, 4.10, 6.1 to 6.7,
decisions D5, D10, D18, D26 and rulings T1, T3, T4, AE1, AE2, AE5, Z1 are the contract; the records are those of the
merged catalogs `lib/mod/mcpserve/catalog`, `http`, `call`, `caller`, `clock` and `endpoints`.

| Part | Content |
|---|---|
| module name | `mcpserve.serve`; descriptor `mcpserve_module` |
| handles | `http.received`, `caller.known`, `caller.refused`, `clock.tick` (all through slots), a routed `rt.step_refused` |
| emits | `http.send` (at most 5 per request, 1 per known or tick, 4 per refusal), `mcpserve.pending` 1, `caller.ask` 1 (per request or known), `mcpserve.resumed` (1, or 4 per refusal), one envelope `call.request_<n>` through the open slot of system `n` (1 to 12), at most one `clock.wake`; for a kept answer (below) one `http.send_blob` instead of the parts, or after the parts (second sighting) up to 5 `io.blob_part` and one `io.blob_close`; then one `mcpserve.answer_kept` |
| folds | `http.received` (damage count, last request seq, conn and service caller class), `http.send` with `last`, `http.closed`, `clock.tick`, `caller.ask`, `mcpserve.pending`, `mcpserve.resumed`, its own `call.request_1` to `_13`, its own `clock.wake`, `rt.step_refused`, `rt.started` into `mcpserve.calls`; `mcpserve.answer_kept`, `io.blob_stored`, `http.closed` and `rt.started` into `mcpserve.kept` |
| reads | `endpoints.table`, `caller.emails`, `mcpserve.calls`, `declare.table` (Front's own table, ruling BN2), `mcpserve.kept` |
| slots | 0 received, 1 closed, 2 send, 3 tick, 4 ask, 5 known, 6 refused, 7 pending, 8 resumed, 9 to 21 `call.request_1` to `_13` (named, folded), 22 to 34 the envelope of system 1 to 13 (open; the subsystem binds each to its `call.request_<n>`; slot 34 is no longer emitted), 35 `clock.wake`, 36 `io.blob_part` and 37 `io.blob_close` (open; Front binds them), 38 `io.blob_stored` (named, folded), 39 `http.send_blob` (open; Front binds it), 40 `mcpserve.answer_kept` (named, folded) |
| state | `mcpserve_state`, 263,152 bytes: one `mcpserve_calls` of 262,248 bytes (`mcpserve.h`): `wake_s` at 262,216, `held_timeouts` at 262,220, `seen_seq` at 262,224, `seen_conn` at 262,232, `seen_caller` at 262,240 and 7 reserved bytes follow the calls; then `mcpserve_kept` (904 bytes) at 262,248 |
| scratch | `mcpserve_scratch`, 1,716,480 bytes: arena 1 MiB, text 32,768, body 262,144, arguments 65,536, answer 262,400 and the server view |

The module is pure: no writable data, no I/O, no allocation, no recursion. Handlers see the state before their own
record is folded.

## A request

1. Nothing when the step's time is unknown, the tail does not cut into the parts the head names, Front's
   declarations are not complete (`endpoints_complete` over `endpoints.table` and `declare.table`, the same function
   `http.route` calls; ruling BN2), or the path and verb do not match an endpoint row that serves MCP: `http.route`
   answers those (D33; the declaring case with 503 and `Retry-After: 1`). Nothing is parked, asked or stored as a
   call before complete.
2. A part with its `headers` bit clear, or bits above the three, is damage (ruling Z1): today's bare 500, counted
   in `damaged` by the fold of the input.
3. `mcp_in_t` is built from the parts: a header whose bit is set is its value, an empty value included; a clear
   bit is an absent header, as today's `httpsrv_header` gives it.
4. The server view (4.10) is rebuilt from `endpoints.table` for the step by `lib/view/served`, whose README has the whole
   rule: tools sorted by system, slot and row,
   one toolset per address; families by `order` then slot, each with its accepted actions in slot order; an action
   whose family or tool is not served, or a tool named by no action or by two, is left out. A tool is served only
   when its system's envelope slot (22 + system - 1) is bound in this build (`mcpserve_served_systems`): a row an
   older build folded from a newer build's declarations, for a system it does not run or a number past its 12, is
   neither listed nor callable (a call is `Unknown tool`, JSON-RPC -32602), and a family left with no action is
   left out. In the same way an action whose index is at or past the `action_count` of Front's own table in this build
   (`declare.table`) is neither listed nor callable: a newer version declared it, and this one runs after a rollback. Its
   row stays in the table, so going forward shows it again at once; nothing is written. The view of a stored call's answer
   (a parked call resumed or refused) counts every system and every action, so a call
   parked before a rollback still gets its own failure answer. A span past the texts
   makes the view unsound and the answer a bare 500.
5. `mcpwrap_route` answers everything but a resolved call; a failure is today's bare 500. The body is capped at
   262,144 bytes of buffer (262,143 of content, as today); the answer is sent as up to five `http.send` of 65,480
   bytes, the last one with `last` 1.
6. A call is admitted by `caller_admit` with the table's service email: a forged token is a bare 403; a refusal is
   today's tool error with its text. Each admitted service identity (2 reader, 4 desk worker, 5 inbox worker) may call
   only the tools of its own list in Front's own server row (`service_tools`, `desk_tools`, `inbox_tools` in
   `declare.table`; no row or no list: none); any other call is answered `Refused: this service token may not use this
   action. Nothing changed.` before anything is parked, asked or sent, so the log holds the request with its identity
   and the refusal (`http.send`). What the module answers without a call (5) reaches a verified service token of enforce
   mode only when it is an admitted service's greeting: `initialize` or a notification. Everything else there,
   `tools/list`, `ping`, an unknown method, tool or action, an old tool name and a broken body included, is a bare 403,
   and so is every such request of another service token (`mcpserve_may_hear`, `src/mcpserve_hear.c`). People, callers
   without a verified sign-in and log mode hear what they always heard. The reader is caller 2, the desk worker 4 and
   the inbox worker 5 (each with the service email); a logged caller is 3, a signed-in person 1. `pending.reader` stays
   0 (person) or 1 (service). The fold of `http.received` keeps its `seq`, connection and service caller class from
   `check.identity` (`seen_seq`, `seen_conn`, `seen_caller`) for service identities only, and the fold of
   `mcpserve.pending` copies that class into
   `call.caller` (at offset 75, from the call's 5 reserved bytes) when `reader` is 1, `head->cause` matches `seen_seq`
   and the connection matches `seen_conn`; it clears those three fields right after, and also on a matching `http.send`
   with `last` or a non-zero-cause `rt.step_refused` whose `head->cause` matches `seen_seq`. `evstep_run` processes one
   step
   synchronously and breadth-first in `evstep_process`, calling `evstep_fold_step` on `http.received` right after its
   handlers run and before any later step, and no Front module emits `http.received`, so no other request is folded
   between a request and its `mcpserve.pending`. On resume, `parked_service_caller` reads `call.caller` and checks it
   against the current table (permitted for that service, or an audited refusal tool), giving the normal service refusal
   when the class is unknown or no longer allowed (never sending as another service); `ask_for_the_next` uses
   `call.caller` for `caller.ask` (skipping a row whose service class is unknown so the wake fires and the next tick
   refuses it), and `caller.ask` uses `caller_service_name(caller)`.
7. A caller in `caller.emails` gets the envelope at once: `call.request {ticket {conn, person, tool row, caller},
   starts, address, args}` on the slot of the tool's system, then `mcpserve.pending {state 1}`. A caller not in the
   list is parked: `mcpserve.pending {state 2}` with the email and the arguments, and `caller.ask` unless another
   parked call already waits on that email.
8. A tool of a system above 12 or of a system whose slot is not bound, a busy connection, a full table (4 calls)
   or parts that do not fit the record get today's internal-failure answer.

## Parked calls

`caller.known` resumes the first parked call on that email (envelope, then `mcpserve.resumed {1, person}`) and, when
another one is parked on it, sends `caller.ask` for that one: the directory answers with `caller.known` again, so calls
that a new caller sends together go on one after the other without a wait for the clock. One a step, because the step
bound counts the largest arguments of every bound system for each call. Should such an ask get lost, each `clock.tick` resumes the next one whose email the people list now holds and whose count this tick does not end.
`caller.refused` answers every call parked on that email with the refusal text of its reason (a reason it does not
know gets the "you are not on the people list" text, ruling T3) and `mcpserve.resumed {2}`. A known or refused that matches no
waiting parked call is not answered (T4). A resumed call whose tool can no longer be sent gets the internal-failure
answer and `mcpserve.resumed {2}`.

## The table

`mcpserve.calls` changes only in folds of the subsystem's own records (AE1): the fold of `mcpserve.pending` opens a
call with `left_s` 100 and `fresh`, keeping the pending record and its tail (the id, the three header values, the
email and the arguments); it copies the service caller class kept by the `http.received` fold into `call.caller` when
`reader` is 1 and `head->cause` and `conn` match; the fold of the envelope keeps its `seq` (adopted by the pending
fold, which follows it in the same step); the fold of `caller.ask` keeps the ask's `seq`; `mcpserve.resumed` moves a
parked call on or frees it. A call is closed by the fold of an `http.send` with `last` for its `conn` (from this module, `mcpserve.reply` or
`http.route`), and gone at `http.closed` and `rt.started` (which also sets `starts`). Every `clock.tick` clears
`fresh`, or lowers `left_s` by `1 + missed`, saturating at 0 (D18, AE2): the wall clock is never read. An
`rt.step_refused` with `cause` 0 (routed back) whose `origin_seq` is a call's envelope or ask `seq` marks it
`refused`; a refused ask marks every call parked on that email. `mcpserve.reply` (T554) answers refused calls and
calls whose count ends; it cannot include this header across the border and mirrors the layout, which the static
asserts of `mcpserve.h` fix. Stored values out of range are counted in `ignored` and open nothing (T1).

## The wake (P751, `plan/wave5/perf-ticks.md`)

`wake_s` is the wake the module last asked for: the fold of `clock.tick` sets it to 0, `rt.started` empties the table
and the fold of its own `clock.wake` takes the least nonzero `after_s`. The need of the table (`mcpserve_need`,
`src/mcpserve_wake.c`) is the least over the used calls of: 1 for a call `refused` or `fresh`, 1 for a parked call
whose email `caller.emails` holds and whose count has not ended, else `left_s` (none at 0). It covers
`mcpserve.reply`'s work too: reply answers refused calls and calls whose count ends, at a tick.

| Step | Posts |
|---|---|
| `clock.tick` | the need of the table the step leaves, from the tick's `at_s`: the tick's fold applied, the call it resumed moved on or closed |
| `http.received` that opens a call | 1 under M9 (nothing when `wake_s` is already 1) |
| `caller.known` | 1 under M9 when another parked call can now resume (its email is the known one or in `caller.emails`) |
| a routed `rt.step_refused` that marks a call | 1 under M9 |
| others | nothing: they only close calls or leave the need as it was |

No scratch copy is needed: each handler knows which call its own records open, move on or close. The fold of
`http.closed` with `HTTP_CLOSED_TIMEOUT` on a call still open counts `held_timeouts` (perf-ticks 5.4 (d)); it
survives `rt.started`, so a check at the end of a run sees every held call.

## Kept answers (`http.send_blob`)

A direct answer (`MCPWRAP_ANSWERED`: `tools/list`, `initialize` and the like, never a tool call's result) of 16,384
bytes (`MCPSERVE_KEPT_LEAST`) up to the answer room is named by its SHA-256 (`lib/fmt/sha256`; the blob driver's name
for content), when the three open slots 36, 37 and 39 are bound (Front binds them; the demo and benches that do not
keep send inline and note nothing). `mcpserve.kept` holds 16 rows, round robin: the first 8 bytes of the name as
`stream`, the conn of its last blob send, the bytes, the name and a phase (`ONCE`, `STREAMING`, `STORED` or
`FAILED`), plus a count of failures. A start keeps the `STORED` rows (their conn set to 0) and clears every other
row and the count: a stored answer is found again only by the SHA-256 of the answer's bytes, so a new build whose
answer differs (a changed menu) goes inline and is stored anew, and a blob missing from the store after a restart
takes the `SEND_FAILED` path of point 3. A start checks the blob of every `STORED` row before it serves: the root
(`lib/drv/rootserve`, `root_kept_mend`) asks `blobs_mend` for each one, which rebuilds a blob that is missing or
damaged (a restore, a copied data directory, a new machine) from the row's `io.blob_part` records in `events.raw`, so
those answers are still sent whole (`apps/club/clubd/tests/kept_test.c`). Only a blob whose parts are not in the file
either still costs one bare 500 for its first request (the socket driver's refusal) before the row goes back to `ONCE`
and the next request is answered inline and stored again. Every such answer ends with one `mcpserve.answer_kept`
(`conn`, `bytes`, `how`, the name), and only that record, `io.blob_stored` and `http.closed` change the rows.

1. No row for the name (first sighting): the answer goes inline and is noted `seen`, which takes a row as `ONCE`.
   Nothing goes to the blob driver, so an answer seen once (the body holds the JSON-RPC id) never reaches the disk.
2. A `ONCE` row with the same bytes and name (second sighting): inline again, then the same bytes go to the blob
   driver as `io.blob_part` records of at most `IO_BLOB_PART_MAX` (`stream` = the name's first 8 bytes, `starts` of
   the call table) and one `io.blob_close`, noted `streamed` (row `STREAMING`). The driver's `io.blob_stored` with
   source `PARTS` for a `STREAMING` row makes it `STORED` when the outcome is OK and the stored length and name are
   the row's; otherwise `FAILED` and counted. A stored record of source `DRIVER`, or for a stream with no
   `STREAMING` row, changes nothing.
3. A `STORED` row with the same bytes and the same 32-byte name: the answer is one `http.send_blob` (48 bytes:
   `conn`, `bytes`, the name) and nothing else, noted `by blob` (the row keeps its conn). The socket driver reads
   the blob through the host; when it is missing or of another length it sends the bare 500 and closes with
   `SEND_FAILED`. That `http.closed` for the row's conn puts the row back to `ONCE` (counted), so the next sighting
   goes inline and stores the bytes again (the blob driver replaces a damaged copy). Other reasons change nothing.
   `failed` counts these closes and failed stores together. A client that hangs up while its blob is being written
   also closes with `SEND_FAILED`, so `failed` counts those hangups too, and that answer is stored once more (the
   blob driver finds the same bytes already kept and writes nothing).
4. A `STREAMING` or `FAILED` row: inline, and nothing is streamed (a failed store is not retried in this start).

The module never reads a blob back: a step may only open blobs its input names, so the name is computed from the
bytes it is about to send, and the blob driver serves only content that hashes to its name.

## Limits and choices

- Twelve systems, not sixteen: the `http.received` handler declares 12 envelope rows besides `pending`, `ask`, `send`,
  `clock.wake` and the four rows of kept answers, and a handler may declare at most 20 emits (`EV_MAX_EMITS`): the
  `http.received` handler is at that cap, so a new emit there needs a row freed or the cap raised. It was
  13 before the wake (ruling CS1); the highest system number any application uses is 4.
- Four calls at once: a tick or a refusal answers at most four (7.3), and each call holds its 65,464-byte tail.
- A resumed call is sent as caller 1 or 2: `mcpserve.pending` carries no log-mode flag.
- A reader on a server with no people list is sent with person 0; a signed-in person there gets the "no people
  list" refusal.
- The fold of `rt.step_refused` cannot compare `origin_system` with the system (folds see no view); the runtime routes
  a refusal only to the system it names.

## Tests

| File | Proves |
|---|---|
| `tests/mcpserve_answer_test.c` | `initialize`, `tools/list`, notifications, broken bodies and empty headers as today; damage |
| `tests/mcpserve_service_test.c` | the reader's calls: a listed tool sent, one not listed or no list refused with one answer and nothing parked or asked, a person not held to the list |
| `tests/mcpserve_hear_test.c` | the reader greeted as a person is and given a bare 403 for 24 other requests, other protocol versions and a long id; another service token given nothing; a person, a logged and an expired caller answered as today |
| `tests/mcpserve_call_test.c` | the envelope and its arguments as today, the book of its seq, readers, logged callers, refusals, 403, failures, a tool of an unbound system unknown |
| `tests/mcpserve_park_test.c` | parking, the ask, resuming, refusals, T3, T4, a restart, an answer after the wait ended |
| `tests/mcpserve_clock_test.c` | the wall clock set back and forward, long stalls, unknown time |
| `tests/mcpserve_wake_test.c` | `a_call_opened_posts_1_unless_wake_s_is_1`, `a_parked_call_posts_1_only_when_its_person_is_known`, `a_routed_refused_call_posts_1`, `a_held_call_closed_by_timeout_is_counted` |
| `tests/mcpserve_refused_test.c` | refused steps leave every conversation open; routed refusals mark the call |
| `tests/mcpserve_table_test.c` | closing, restarts, busy connections, tools of systems past the slots hidden (13, 16, 255), a family keeping only its served actions, no people list, broken tables |
| `tests/mcpserve_parts_test.c` | the largest body in five parts, one byte more is a bare 500 |
| `tests/mcpserve_keep_test.c` | the first sighting only noted, the second inline and streamed (parts, close, stream), one-off answers never streamed, a stored answer as one `http.send_blob` noted with its conn, a refused blob (`SEND_FAILED` close) answered inline and stored again, other closes or conns change nothing, a store of other bytes or another name never sent, a failed store inline and never streamed again, no stored record inline, a start forgets rows not yet stored and keeps a stored one, a menu changed across a start sent and stored anew, a blob missing after a start answered inline and stored again, small answers and unwired benches note nothing, a `DRIVER` or unknown record not kept, at most 16 rows |
| `tests/mcpserve_stored_test.c` | stored records with extreme values (T1), saturating counters |
| `tests/mcpserve_newer_test.c` | actions past this build's count not listed and not run, the list byte for byte that of a log without them, all of them known changes nothing, a row without a name hidden, a waiting call answered |
| `tests/mcpserve_declaring_test.c` | ruling BN2: before complete a call and a list are not routed, parked, asked or stored; the same call is routed once complete |
| `tests/mcpserve_pair_test.c` | `http.route` and `mcpserve.serve` in one subsystem: for every state the pair fuzz draws (3 Front tables, 5 endpoint tables, 5 paths, 5 verbs, known and unknown time, stored or not, 3 bodies: 4,500 records) exactly one of them answers, or the catalog refuses the record before either sees it (a verb out of range not stored); each state twice, through the kits and with both handlers called directly on one view |
| `tests/mcpserve_pair_fuzz.c` | the same property for states drawn from the input: every input directly, one in 16 also through the kits (a kit delivery digests every state it checks, the 573,368-byte table among them) |
| `tests/mcpserve_fuzz.c` | stored pending, resumed and known records first, then requests, ticks, answers and refusals; the table always refolds to itself |

`tests/mcpserve_bench.c` is the bench kit: the subsystem with fixtures for `endpoints.table`, `declare.table` (empty
unless a test sets it: an empty table owes nothing) and `caller.directory` and a refuser; the kit judges every step's
`clock.wake` against `mcpserve_need` (single poster); `tests/mcpserve_pair.c`
the pair kit (both modules, one kit for each so their outputs are told apart), and `tests/mcpserve_menu.c` the invented menu with an oracle built on today's `mcp_handle`.
