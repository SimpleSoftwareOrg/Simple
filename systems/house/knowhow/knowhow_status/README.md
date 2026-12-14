# knowhow.status

A pure module of House's `knowhow` subsystem (F532). It answers the tool `get_knowhow_status` (row 0 of `knowhow_table`,
Front family `knowhow`, action `status`): one `call.reply` per `call.asked` of its tool, in the same step.

The answer says that the know-how base is not open yet and counts the facts House has received, read from
`knowhow.tally`: people (`people.added`, `named`, `email_set`, `removed`, `owners_seeded`), calendar (`calendar.event_set`,
`event_named`, `event_slugged`, `event_removed`, `series_set`, `event_series_set`, `series_removed`), staff roles, notification answers (`notify.opened`,
`rejected`) and texts stored (`io.blob_stored`). So the first release of House can be checked in production: every route
into it delivers.

Another tool number, a nonzero `ticket.reserved`, a tail that is not `args_bytes` long or a caller class outside 1..3
answer `Failed: the know-how status is not available.` as an error. F533 replaces the answer with the article counts.

Files: `knowhow_status.h`, `src/knowhow_status_glue.c` (handler, read of `knowhow.tally`, emit), `src/knowhow_status_on.c`
(the answer), `tests/knowhow_status_test.c` (through `lib/rt/evtest` with the tally preset).
