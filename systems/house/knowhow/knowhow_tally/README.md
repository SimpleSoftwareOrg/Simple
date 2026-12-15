# knowhow.tally

A pure module of House's `knowhow` subsystem (F532). It folds every fact that other systems route into House and that
no House module reads yet, plus the blob store's `io.blob_stored` answer, into one counter per kind (selector
`knowhow.tally`, 16 × u32, 64 bytes; a counter stops at `UINT32_MAX`). It has no handler and emits nothing.

Why it exists: a new system's first release must carry every route from an already-known kind (lead, 2026-12-14), and the
strict wiring check refuses a routed kind that nothing in the target system folds (`event-without-subscriber`). The
modules of F533 to F538 take these kinds over; the counters then stay as a cheap check that the routes deliver, and
`knowhow.status` shows them.

| Place | Kind |
|---|---|
| 0, 1 | `notify.opened`, `notify.rejected` (Front) |
| 2 to 6 | `people.added`, `named`, `email_set`, `removed`, `owners_seeded` (Venue) |
| 7 to 13 | `calendar.event_set`, `event_named`, `event_slugged`, `event_removed`, `series_set`, `event_series_set`, `series_removed` (Venue) |
| 14 | `staff.contracts_role_set` (Venue) |
| 15 | `io.blob_stored` (the blob store's answer, `knowhow` scope) |

Files: `knowhow_tally.h` (places, state, descriptor), `src/knowhow_tally_glue.c` (thunks, folds, selector),
`src/knowhow_tally_on.c` (the counting), `tests/knowhow_tally_test.c`.
