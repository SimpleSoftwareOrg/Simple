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
| handles | `http.received`, `caller.known`, `caller.refused`, `clock.tick` (all through slots) |
| emits | `http.send` (at most 5 per request, 1 per tick, 4 per known or refusal), `mcpserve.pending` 1, `caller.ask` 1, `mcpserve.resumed` (1 per tick, 4 per known or refusal), envelopes `call.request_<n>` through the open slot of system `n` (1 to 13): one per request or tick, up to 4 per known, each slot declared with 4 for a known |
| folds | `http.received` (damage count), `http.send` with `last`, `http.closed`, `clock.tick`, `caller.ask`, `mcpserve.pending`, `mcpserve.resumed`, its own `call.request_1` to `_13`, `rt.step_refused`, `rt.started` into `mcpserve.calls` |
| reads | `endpoints.table`, `caller.emails`, `mcpserve.calls`, `declare.table` (Front's own table, ruling BN2) |
| slots | 0 received, 1 closed, 2 send, 3 tick, 4 ask, 5 known, 6 refused, 7 pending, 8 resumed, 9 to 21 `call.request_1` to `_13` (named, folded), 22 to 34 the envelope of system 1 to 13 (open; the subsystem binds each to its `call.request_<n>`) |
| state | `mcpserve_state`: one `mcpserve_calls` of 262,216 bytes (`mcpserve.h`) |
| scratch | `mcpserve_scratch`, 1,697,024 bytes: arena 1 MiB, text 32,768, body 262,144, arguments 65,536, answer 262,400 and the server view |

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
4. The server view (4.10) is rebuilt from `endpoints.table` for the step: tools sorted by system, slot and row,
   one toolset per address; families by `order` then slot, each with its accepted actions in slot order; an action
   whose family or tool is not served, or a tool named by no action or by two, is left out. A span past the texts
   makes the view unsound and the answer a bare 500.
5. `mcpwrap_route` answers everything but a resolved call; a failure is today's bare 500. The body is capped at
   262,144 bytes of buffer (262,143 of content, as today); the answer is sent as up to five `http.send` of 65,480
   bytes, the last one with `last` 1.
6. A call is admitted by `caller_admit` with the table's service email: a forged token is a bare 403; a refusal is
   today's tool error with its text; a reader is caller 2 with the service email, a logged caller 3, a signed-in
   person 1.
7. A caller in `caller.emails` gets the envelope at once: `call.request {ticket {conn, person, tool row, caller},
   starts, address, args}` on the slot of the tool's system, then `mcpserve.pending {state 1}`. A caller not in the
   list is parked: `mcpserve.pending {state 2}` with the email and the arguments, and `caller.ask` unless another
   parked call already waits on that email.
8. A tool of a system above 13 or of a system whose slot is not bound, a busy connection, a full table (4 calls)
   or parts that do not fit the record get today's internal-failure answer.

## Parked calls

A directory answer settles every call parked on its email, in arrival order (`opened_seq`, not the table's order), in
its own step, by one walk (`settle_every_parked`): `caller.known` resumes each (envelope, then
`mcpserve.resumed {1, person}`); `caller.refused` answers each with the refusal text of its reason (a reason it does not
know gets the "could not be added" text, ruling T3) and `mcpserve.resumed {2}`. A known or refused that matches no
waiting parked call is not answered (T4), so the second `caller.known` the directory system sends for one ask (the
answer with the ask's `conn` and the announcement of the added person with `conn` 0, ruling N7) changes nothing. A
resumed call whose tool can no longer be sent gets the internal-failure answer and `mcpserve.resumed {2}`. If an emit
fails the walk stops there; the step is then refused and the calls stay parked.

Each `clock.tick` resumes the oldest parked call whose email the people list holds and whose count this tick does not
end, one per tick. A known resumes everything, so the tick is only the way back for a known whose step was refused:
the directory folded the known, its outputs were dropped, and no second known comes
(`a_refused_resume_is_done_again_at_the_next_tick`).

The step bound of a known with 4 calls: the known, 4 envelopes per bound envelope slot (all four may go to one
system), 4 `mcpserve.resumed` and 4 one-part `http.send`, so `(4 N + 4) x R + 576` with `R` = 65,552: for the club's
Front (`N` = 2) 787,200, below its largest bound (1,916,000, pinned by `apps/club/app/tests/club_wiring_test.c`) and its
2,097,152-byte step; for the demo's Front (`N` = 1) 524,992, below its 1,048,576.

## The table

`mcpserve.calls` changes only in folds of the subsystem's own records (AE1): the fold of `mcpserve.pending` opens a
call with `left_s` 100 and `fresh`, keeping the pending record and its tail (the id, the three header values, the
email and the arguments); the fold of the envelope keeps its `seq` (adopted by the pending fold, which follows it in
the same step); the fold of `caller.ask` keeps the ask's `seq`; `mcpserve.resumed` moves a parked call on or frees
it. A call is closed by the fold of an `http.send` with `last` for its `conn` (from this module, `mcpserve.reply` or
`http.route`), and gone at `http.closed` and `rt.started` (which also sets `starts`). Every `clock.tick` clears
`fresh`, or lowers `left_s` by `1 + missed`, saturating at 0 (D18, AE2): the wall clock is never read. An
`rt.step_refused` with `cause` 0 (routed back) whose `origin_seq` is a call's envelope or ask `seq` marks it
`refused`; a refused ask marks every call parked on that email. `mcpserve.reply` (T554) answers refused calls and
calls whose count ends; it cannot include this header across the border and mirrors the layout, which the static
asserts of `mcpserve.h` fix. Stored values out of range are counted in `ignored` and open nothing (T1).

## Limits and choices

- Thirteen systems, not sixteen: the `http.received` handler declares 13 envelope rows besides `pending`, `ask` and
  `send`, and a handler may declare at most 16 emits (`EV_MAX_EMITS`).
- Four calls at once: a tick answers at most four (7.3), a known or a refusal settles at most four, and each call holds
  its 65,464-byte tail.
- A resumed call is sent as caller 1 or 2: `mcpserve.pending` carries no log-mode flag.
- A reader on a server with no people list is sent with person 0; a signed-in person there gets the "no people
  list" refusal.
- The fold of `rt.step_refused` cannot compare `origin_system` with the system (folds see no view); the runtime routes
  a refusal only to the system it names.

## Tests

| File | Proves |
|---|---|
| `tests/mcpserve_answer_test.c` | `initialize`, `tools/list`, notifications, broken bodies and empty headers as today; damage |
| `tests/mcpserve_call_test.c` | the envelope and its arguments as today, the book of its seq, readers, logged callers, refusals, 403, failures |
| `tests/mcpserve_park_test.c` | parking, the ask, a known resuming every call parked on its email in arrival order (3 and 4 calls, two emails), a known with nothing parked, refusals, T3, T4, a restart, an answer after the wait ended |
| `tests/mcpserve_clock_test.c` | the wall clock set back and forward, long stalls, unknown time |
| `tests/mcpserve_refused_test.c` | refused steps leave every conversation open; routed refusals mark the call |
| `tests/mcpserve_table_test.c` | closing, restarts, busy connections, systems past the slots, no people list, broken tables |
| `tests/mcpserve_parts_test.c` | the largest body in five parts, one byte more is a bare 500 |
| `tests/mcpserve_stored_test.c` | stored records with extreme values (T1), saturating counters |
| `tests/mcpserve_declaring_test.c` | ruling BN2: before complete a call and a list are not routed, parked, asked or stored; the same call is routed once complete |
| `tests/mcpserve_pair_test.c` | `http.route` and `mcpserve.serve` in one subsystem: for every state the pair fuzz draws (3 Front tables, 5 endpoint tables, 5 paths, 5 verbs, known and unknown time, stored or not, 3 bodies: 4,500 records) exactly one of them answers, or the catalog refuses the record before either sees it (a verb out of range not stored); each state twice, through the kits and with both handlers called directly on one view |
| `tests/mcpserve_pair_fuzz.c` | the same property for states drawn from the input: every input directly, one in 16 also through the kits (a kit delivery digests every state it checks, the 552,120-byte table among them) |
| `tests/mcpserve_fuzz.c` | stored pending (sound parked ones too), resumed and known records first, then requests, ticks, answers and refusals; the table always refolds to itself; a model in plain C (its own email equality, never the module) says which calls a delivered known or refusal settles, in which order, that none is left waiting, and that a tick resumes at most one |

A mutant whose known resumes only the first parked call fails `every_call_parked_on_an_email_resumes_on_known` and
the fuzz target; the run that repeats is `setarch -R <mcpserve_fuzz__bin> -seed=1 -runs=200000 -reload=0
-rss_limit_mb=2048 -artifact_prefix=<scratch>/` (the mutant aborts at about run 72,000; the module passes all 200,000).

`tests/mcpserve_bench.c` is the bench kit: the subsystem with fixtures for `endpoints.table`, `declare.table` (empty
unless a test sets it: an empty table owes nothing) and `caller.directory` and a refuser; `tests/mcpserve_pair.c`
the pair kit (both modules, one kit for each so their outputs are told apart), and `tests/mcpserve_menu.c` the invented menu with an oracle built on today's `mcp_handle`.
