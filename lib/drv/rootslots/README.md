# rootslots: the composition root's slot table

A part of the composition root (`lib/drv/root`), split from it under the gate's driver cap of 1,000 lines (P723,
"Gate dry run on wave5" in `plan/wave5/decisions.md`). It turns the application's bindings into the tables the driver
loop and the drivers take, and holds the small drivers that fill a slot. It knows no root type: the root hands it
one binding at a time as a `root_wish {system, kind, reply}` and prints every finding itself. External names keep the
`root_` prefix because they are the root's, so the root's merged tests read them unchanged.

| File | What it holds |
|---|---|
| `rootslots.h` | the slot numbers `ROOT_SLOT_*`, `root_wish`, `root_wiring` (the loop's drivers and bindings, the clock's bindings, the HTTPS, blob and socket kind rows), `root_counter`, `root_spent`, `root_hold`, the calls |
| `src/rootslots_wire.c` | `root_entry_of`; one `root_wire_*` per driver: socket, HTTPS (with its blob row), blobs, console, clock (ticks, wakes, kind 0); `root_clock_misfit` |
| `src/rootslots_outlets.c` | `root_wire_front` (the front system's three http inputs), `root_wire_drop`, `root_wire_media`, `root_wire_exports`, `root_unbound_outlet` |
| `src/rootslots_drivers.c` | the idle driver (a slot with no rows), the drop driver, the exchange counter, the lock hold |

## Rules

- Each `root_wire_*` answers false when the binding does not fit its driver; the root then prints
  `the binding <system> <kind> does not fit the application` and exits 1. A fit adds a loop binding
  `{system, kind, slot}` and, where the driver needs one, a kind row.
- `root_wire_clock` takes `clock.tick` (a clock row `{system, tick_kind}`; a second tick of one subsystem does not
  fit), `clock.wake` (the wake of its subsystem's row, and a loop binding to `ROOT_SLOT_CLOCK`; a second does not
  fit) and kind 0 (a loop binding to `ROOT_SLOT_CLOCK`). A row is one per (system, scope). After every binding,
  `root_clock_misfit` names the first row with a wake and no tick, then the first kind-0 clock binding of a system
  with no tick.
- `root_wire_media` takes the `upload.*` entries and kind 0 of one system. It finds the handler's kinds by their entries:
  `upload.asked`, `upload.sent` and `upload.finished` must be inputs and outlets of the system (the handler frees its place
  in the inbox when it sees its own event come back), `upload.answer`, `upload.serve`, `upload.revoked` and `upload.sweep`
  outlets. Otherwise the binding does not fit.
- `root_wire_exports` takes `export.write` and `export.drop` of one system that has both as outlets and `export.written`
  as an input.
- `root_wire_drop` refuses the entries another driver takes (`outcall.request`, `outcall.request_blobs`,
  `outcall.request_headers`, `io.blob_part`, `io.blob_close`, `io.line`, `clock.wake`, `http.send`, `http.received`,
  `http.refused`, `rt.step_refused`) and the front's three http inputs.
- `root_wire_call` takes `outcall.request`, `outcall.request_blobs` or `outcall.request_headers` with its matching
  answer entry in the same scope and needs only `io.blob_stored` in that scope: its blob row has `stored_only` true
  and part and close kinds 0. The base `outcall.request` binding also wires the blob and header request/answer pairs
  when both entries of a pair are in the same catalog scope, adding a loop binding for each new request kind; when
  a catalog lacks either entry of a pair nothing is added for it. Each HTTPS row holds one optional pair per new
  kind: at most `HTTPS_SYSTEMS` (4) rows, one per (system, scope), and at most 3 request/answer pairs per row.
  The fields already live in `https_kinds`, so `root_wiring` and `root_memory` keep their sizes.
  `root_wire_store` takes `io.blob_part` or `io.blob_close` with an `io.blob_stored` reply and needs all three in
  the scope: its row writes. Rows are one per (system, stored kind); a writing row replaces an answers-only row of
  the same key, never the other way round.
- `root_unbound_outlet` finds the first outlet (systems in order, outlets in order) that no loop binding names; kind 0
  is not an outlet of its own.
- The drop driver counts each delivery, saturating at `UINT64_MAX`. The counter counts HTTPS exchanges, saturating.
  It gives the transport a `root_spent` to fill with the milliseconds of the look-up, the connect, the handshake and the
  answer (`root_asked.spent`; a caller without use for it leaves it NULL). The root sets them to 0 before every turn of
  the loop. They are for the line about a slow turn only and never reach the HTTPS driver, an input or the event file.
  The counter calls the world's `root_exchanger`, a type distinct from the HTTPS driver's `https_transport`. The hold
  answers "held" from the root's `locked` flag and releases nothing.

## Tests

Through the root: `lib/drv/root/tests` (`root_bindings_test`, `root_drop_test`, `root_console_test`,
`root_clock_test`, `root_store_test`, `root_outcall_test`, `root_start_test` and the rest run every line of this
package), `root_wiring_fuzz` and `lib/drv/root/tests/mutate.sh`.
