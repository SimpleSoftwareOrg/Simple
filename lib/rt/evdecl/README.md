# evdecl

The declaration types of the event runtime: entries and fields, handlers, reads, selectors, modules, instances,
subsystems, systems, routes and applications, the kind scheme, the limits, the refusal reasons, and the runtime's
own catalog `rt` with its lock file. `evdecl.h` is a byte-for-byte copy of section 3.2 of `plan/wave5/runtime.md`,
and `runtime.lock` is the lock block of that section (its `reason` range line is `1 10` since T517c; no entry hash covers a range). Other modules are written against both; neither changes
without a change of the plan.

The header is declarations. The only data is the runtime catalog, `src/evdecl_runtime.c`: constant rows, no
writable data, no I/O, no calls. It depends on `lib/rt/evcontract` only.

## Retired routes

`ev_application.retired` (with `retired_count`) lists the routes a build removed, as full `ev_route` rows. It is
append-only, like a catalog: a route leaves `routes` and enters `retired` in the same change and never leaves
`retired`. Only `evlink` reads it, when a file's last OPEN lists a route the build lacks: a retired route takes the
removed-route search (`EVLINK_DROPPED` while records are pending), any other route between known kinds and systems is
`EVLINK_UNSAFE` (ruling CX). Applications that never removed a route leave both fields zero.

## The kind scheme

A kind is `scope × 4096 + index` in the owning system's numbering. A catalog has at most 4,095 entries, so the
largest kind of any scope is one below `EV_SCOPE_KINDS` entries and `EV_NO_KIND` (`0xFFFF`) is never formed.

| Scope | Constant | Meaning |
|---|---|---|
| 0 | `EV_SCOPE_RUNTIME` | the runtime catalog `rt` |
| 1 to 5 | `EV_SCOPE_FIRST_SUBSYSTEM` to `EV_SCOPE_LAST_SUBSYSTEM` | the subsystems of a system, by slot |
| 14 | `EV_SCOPE_SLOT` (evcontract) | a module's slots; never stored |
| 15 | `EV_SCOPE_FOREIGN` | the system's foreign catalog |
| 16 | `EV_SCOPE_LIBRARY` | a library catalog's own scope marker; never part of a kind |

`EV_SCOPE_COUNT` is 16, the number of scopes a kind can carry.

## Limits

| Constant | Value | Constant | Value |
|---|---|---|---|
| `EV_MAX_SYSTEMS` | 16 | `EV_MAX_ROUTES` | 512 |
| `EV_MAX_SUBSYSTEMS` | 5 | `EV_MAX_INPUTS` | 256 |
| `EV_MAX_INSTANCES` | 20 | `EV_MAX_OUTLETS` | 256 |
| `EV_MAX_SHARED` | 8 | `EV_MAX_NAME_BYTES` | 47 |
| `EV_MAX_ENTRIES` | 4,095 | `EV_MAX_STEP_BYTES` | 16,777,216 |
| `EV_MAX_LIBRARIES` | 16 | `EV_MAX_INBOX_BYTES` | 67,108,864 |
| `EV_MAX_HANDLERS` | 64 | `EV_MAX_INBOX_INPUTS` | 65,536 |
| `EV_MAX_EMITS` | 20 | `EV_MAX_STATE_BYTES` | 67,108,864 |
| `EV_MAX_MOST` | 64 | `EV_MAX_SCRATCH_BYTES` | 16,777,216 |
| `EV_MAX_MOST_IN_BYTES` | 512 | | |
| `EV_MAX_READS` | 16 | `EV_MAX_SELECTORS` | 8 |
| `EV_MAX_FOLDS` | 64 | `EV_MAX_SLOTS` | 64 |
| `EV_MAX_BINDS` | 64 | `EV_MAX_FIELDS` | 64 |

`EV_MAX_MOST_IN_BYTES` is the limit of `most` for an emit row that names `bytes`. `ev_emit.bytes` 0 says nothing about
bytes: each of the `most` records may be as long as its entry allows. Another number grants the records of that row
together at most so many payload bytes in one handler call, for a module that sends many short records of a kind whose
longest is large. `evplan` then counts the bytes once instead of `most` times, and `evstep` refuses a call that goes
past them as it refuses one record too many. One emit row of a handler may name `bytes`.

## Record overheads

| Constant | Bytes | Meaning |
|---|---|---|
| `EV_RECORD_EVENT_OVERHEAD` | 48 | an EVENT record is 48 + round8(len): 16-byte frame, 32-byte head |
| `EV_RECORD_RECEIVED_OVERHEAD` | 64 | a RECEIVED record is 64 + round8(len): adds origin sequence and offset |
| `EV_STEP_REFUSAL_BYTES` | 80 | one refusal record: 48 + the 32-byte `rt.step_refused` |
| `EV_INBOX_ENTRY_OVERHEAD` | 8 | an inbox entry is 8 + round8(len) |

## Refusal reasons

`EV_REFUSED_NONE` 0, `UNDECLARED_EMIT` 1, `TOO_MANY_EMITS` 2, `BAD_LENGTH` 3, `INVALID_EMIT` 4,
`OPEN_RESERVATION` 5, `COMMIT_WITHOUT_RESERVE` 6, `OVER_BUDGET` 7, `STATE_CHANGED` 8, `SEAL_BROKEN` 9,
`BLOB_WINDOWS` 10 (a handler call asked for a third blob window, `plan/wave5/runtime.md` 3.8 "Blob windows"; ruling AC3, T517c).

## The runtime catalog

`ev_rt_catalog`: name `rt`, scope 0, no libraries. All entries are external and recorded only.

| Index | Entry | Fixed part (offset) | Tail |
|---|---|---|---|
| 0 | `rt.step_refused` | `at_seq u64` (0), `origin_seq u64` (8), `reason u16` (16) bounded 1..10, `module u16` (18), `kind u16` (20), `emit_kind u16` (22), `origin_system u16` (24), `reserved u8[6]` (26) | none |
| 1 | `rt.started` | `starts u64` (0) | none |
| 2 | `rt.version` | `digest u8[32]` (0), `index u16` (32) bounded 1..65535, `form u16` (34) bounded 1..2, `reserved u8[4]` (36) | none |

`rt.version` says which code a version number of a system stands for (`ev_version`): `digest` is the SHA-256 of the
program file (`form` `EV_VERSION_PROGRAM`) or of the system's shared object (`EV_VERSION_SHARED_OBJECT`), `index` the
number that the head of each record carries (`ev_head_version`), at most `EV_VERSION_LAST`; then 1 comes again. Only
the host writes it (`lib/rt/evhost`, "The version that wrote a record"). Every OPEN record lists the length and the
hash of this catalog for each system, so a new entry changes these 40-byte rows in the files of every program.

`runtime.lock` is a plain data file next to the header; no build rule carries it. The code that checks it against
`ev_rt_catalog` is `lib/rt/evcat`, which owns the lock test.

## Tests

| File | Proves |
|---|---|
| `tests/evdecl_runtime_rows_test.c` | all rows field by field against the structs, `reason` bounded 1..10, `index` 1..65535, `form` 1..2 and nothing else bounded, border and use, the catalog |
| `tests/evdecl_layout_test.c` | sizes and offsets of `ev_step_refused`, `ev_started` and `ev_version`, no padding, reasons numbered, `EV_REFUSED_SEAL_BROKEN` still 9 and `EV_REFUSED_BLOB_WINDOWS` 10, the last reason, enum values |
| `tests/evdecl_limits_test.c` | `inbox_inputs` and `EV_MAX_INBOX_INPUTS`, every formable kind below `EV_NO_KIND`, the scopes, record overheads against section 8.2, the limits |
