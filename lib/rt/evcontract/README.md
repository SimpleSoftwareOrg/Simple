# evcontract

The module contract of the event runtime: the 32-byte event head, `ev_out`, `ev_view`, the contract calls a
module makes, and the handler and fold function types.

**This header is frozen.** It is a byte-for-byte copy of section 3.1 of `plan/wave5/runtime.md`, and every
module of every system is written against it. Nothing may change it once it is merged; a new need gets a new
header, never an edit of this one. Exceptions so far: (#1564) `ev_head_version` was added and the 2 bytes `reserved`
of the head got a meaning (size, places and names of all fields stayed, so a module needs no change); and `ev_out`
now points to a constant `ev_out_ops` table while `ev_reserve`, `ev_commit`, `ev_scratch` and `ev_view_blob` are
ordinary functions defined in `src/evcontract.c`.

## The event head

An event is the head followed by its payload. The head is 32 bytes with no padding; the payload starts at
byte 32 and is 8-aligned. An event is at most `EV_MAX_EVENT_BYTES` (65,536) bytes, head included.

| Offset | Bytes | Field | Type | Meaning |
|---|---|---|---|---|
| 0 | 4 | `len` | `uint32_t` | payload bytes after the head: the entry's fixed part plus the tail in use |
| 4 | 2 | `kind` | `uint16_t` | `scope × 4096 + index` in the owning system's numbering; never `EV_NO_KIND` |
| 6 | 2 | `reserved` | `uint16_t` | the number of the version of the system that wrote the event, read with `ev_head_version`; 0: not known. In a received record: of the receiving system. See below |
| 8 | 8 | `seq` | `uint64_t` | position in the owning system's stream, from 1 |
| 16 | 8 | `cause` | `uint64_t` | `seq` of the event whose handler emitted this one; 0 for an input (a driver input, a routed input or `rt.started`), and stored as 0; inside an imported range any value. In memory, for a routed record: its number in the source's stream, read only with `ev_source_seq` (below) |
| 24 | 8 | `time_us` | `int64_t` | the step's stamp, microseconds since 1970 UTC; `INT64_MIN` when unknown; not monotonic within a stream, across steps or systems |

The field widths and offsets are fixed by `_Static_assert` in the header and proved by
`tests/evcontract_head_test.c`. Byte order is the machine's.

## The version that wrote an event

`reserved` holds the number of the version of the system that wrote the event; 0 means not known, as in every event
of a program that gives its host no digests. The field keeps its name, because many places use it. The rules:

- **What a number stands for:** the last `rt.version` of that system with that number before the record, in the same
  event file. After 65,535 the numbers begin again at 1, so a reader never keeps one table for a whole file, and never
  one for several files: number 5 of a system in two files can be two programs.
- **In a received record** it is the number of the receiving system. The number of the source stands in the record of
  the source.
- Readers of files (`lib/rt/rawfile`, `lib/rt/evreplay`) take every number. Only the host writes one other than 0
  (`lib/rt/evhost`, "The version that wrote a record"): `rawfile_put_event` refuses it.
- A module never sees the number. Its answer must not depend on who wrote an event, so the runtime gives a handler
  and a fold a head with 0 (`evstep_head_of` in `lib/rt/evstep`). A driver or an outlet is no module: it gets the
  stored head, with its number.

## Constants

| Name | Value | Meaning |
|---|---|---|
| `EV_HEAD_BYTES` | 32 | size of the head |
| `EV_ALIGN` | 8 | alignment of every head, payload, buffer and area |
| `EV_MAX_FIXED_BYTES` | 256 | largest fixed part of an entry |
| `EV_MAX_EVENT_BYTES` | 65,536 | largest event, head included |
| `EV_MAX_PAYLOAD_BYTES` | 65,504 | largest payload |
| `EV_SCOPE_KINDS` | 4,096 | kinds per scope; a catalog has at most 4,095 entries |
| `EV_SCOPE_SLOT` | 14 | the scope of a module's slots, never stored |
| `EV_NO_KIND` | `0xFFFF` | never a kind; what `ev_view_kind` returns past the slots |
| `EV_BLOB_HASH_BYTES` | 32 | size of a blob hash |

## Declarations

| Name | Meaning |
|---|---|
| `ev_bytes` | a read-only byte range; used for the tail argument of typed folds |
| `ev_view_read` | one declared read of the instance: the state object and its size |
| `ev_view` | everything a handler may read besides the fixed part of its event: its reads, the tail of the event being handled, the blob window, its relocated slots, its system number (index + 1) and its scope base (`scope × 4096`). The runtime owns it; a handler gets it `const` |
| `ev_out_ops` | constant function table for `reserve`, `commit` and `scratch` |
| `ev_out` | where a handler's outputs go: a pointer to a constant `ev_out_ops` table and a host pointer; the runtime owns it |
| `ev_handle_fn` | the common type of a handler row's thunk: `head` points to the runtime's local copy of the head, `payload` to the record's payload in the group area, read-only, `head->len` bytes |
| `ev_fold_fn` | the common type of a fold row's thunk: `state` is the instance's state object plus the selector's offset |
| `ev_reserve` | returns `len` zeroed payload bytes, 8-aligned, inside the host's area, or `NULL` once the step is refused. `kind` may be a slot (scope 14), relocated for the calling instance. Called only by glue emit functions |
| `ev_commit` | closes the open reservation. It checks nothing; checks and sealing happen when the handler returns |
| `ev_scratch` | the module's scratch memory, zeroed before this call, `*bytes` set to its declared `scratch_bytes`; `NULL` and 0 when it declares none |
| `ev_view_state` | the state object of the instance's `index`-th declared read when its size is `bytes`, else `NULL` |
| `ev_view_tail` | the tail of the event being handled, read in place, and its length; `NULL` and 0 when it has none |
| `ev_view_blob` | a read-only window on the blob with this 32-byte hash and its length, or `NULL` and 0; always `NULL` in phase 1. A module asks only for a blob named in an event it handles |
| `ev_view_kind` | the real kind of slot `index` for this instance, `EV_NO_KIND` past the slots |
| `ev_view_base`, `ev_view_system` | the instance's scope base and system number, for values a module writes into payloads |
| `ev_time_known` | false when `time_us` is `INT64_MIN` |
| `ev_head_version` | the number of the version of the system that wrote the event (`reserved`); 0 when it is not known, and always 0 in a head the runtime gives to a handler or a fold |

## The source number of a routed event (`evsource.h`)

`ev_source_seq(head)` is the position a routed event has in its source system's stream. The runtime puts it in the
`cause` of the head it gives to folds and handlers (`evstep_head_of` in `lib/rt/evstep`); the stored bytes keep 0.
Call it only in a fold or handler of a kind that a route delivers: for any other kind `cause` has the meaning of the
table above. Two events of one source compare by it in the order the source wrote them, whatever their times say
and whichever arrived first. 0 means that no source is known (a test that sets none). An `rt.step_refused` routed
back to its origin keeps `cause` 0.

It is a header of its own because `evcontract.h` is frozen.

## What the contract calls guarantee, and what they assume

| Call | Defined for | Assumes (the runtime's side of the contract) |
|---|---|---|
| `ev_reserve`, `ev_commit`, `ev_scratch` | every argument value; they pass `out`, `kind`, `len` and `bytes` through unchanged and return what the function returns | `out`, `out->ops` and its three function pointers are valid; the runtime never hands a module an `ev_out` with a `NULL` table or function |
| `ev_view_state` | every `index` and `bytes`: an index at or past `read_count` or a size that differs gives `NULL` without reading the table | `reads` has `read_count` rows |
| `ev_view_tail` | every view | `bytes` is valid; `tail` is `NULL` exactly when `tail_bytes` is 0 |
| `ev_view_blob` | every view: `*bytes` is 0 before anything else; with no blob function the result is `NULL` and the hash is not read | `bytes` is valid |
| `ev_view_kind` | every `index`: at or past `slot_count` gives `EV_NO_KIND` without reading the table | `slots` has `slot_count` entries |
| `ev_time_known` | every head | `head` is valid |

## Rules for a module author

- Never read or write an event through a typed pointer into byte storage. A thunk copies the fixed part into a
  local of the entry's type with `memcpy`; the tail is read in place as `const unsigned char *` and a length.
- Call `ev_reserve`, `ev_view_state` and the other contract calls only from the module's glue
  (`src/<module>_glue.c`); module code uses the glue's typed emit functions and read accessors.
- Every pointer from the view, from `ev_reserve`, from `ev_scratch`, and the `head` and `payload` arguments,
  is valid only during the call. A handler keeps none of them.
- After a `NULL` from `ev_reserve` (an emit function's false or `NULL`) the step is already refused: return at
  once. Nothing is lost when nobody looks: the runtime remembers the refusal, takes no further event of the step and
  stores none of it. So an emit function without a tail may be `void`; one with a tail returns where the tail goes.
- A handler sees every state as of the event before the one it handles; the cascade is breadth first.
- Time may be unknown (`ev_time_known`) and is not monotonic.
- Ranges protect new input, not memory: a value used as an index, a size or a count is bounds-checked in code,
  in folds and handlers alike.
- A module never handles a runtime kind other than `rt.started`, never emits one, and may fold both.
- A module names kinds it does not own only through slots (`EV_SCOPE_SLOT × EV_SCOPE_KINDS + i`), and reads
  their real kinds with `ev_view_kind`.

## Tests

| File | Proves |
|---|---|
| `tests/evcontract_head_test.c` | head size, field widths and offsets, byte image of a head, constants, the kind scheme, `ev_time_known`, `ev_head_version` |
| `tests/evcontract_out_test.c` | `ev_reserve`, `ev_commit` and `ev_scratch` reach their `ev_out_ops` functions with the right arguments and return their results, including switching between two constant tables |
| `tests/evcontract_view_test.c` | `ev_view_state` (index past the reads, wrong size, no reads), `ev_view_tail`, `ev_view_kind` (past the slots, no slots), `ev_view_base`, `ev_view_system` |
| `tests/evcontract_blob_test.c` | `ev_view_blob` with and without a blob function |
| `tests/evsource_test.c` | `ev_source_seq` is the head's `cause`, 0 included |
| `tests/evcontract_types_test.c` | a handler thunk and a fold thunk of the common types, in the glue's shape |
