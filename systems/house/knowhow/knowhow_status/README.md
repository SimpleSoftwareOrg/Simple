# knowhow.status

A pure module of House's `knowhow` subsystem (F532). It answers the tool `get_knowhow_status` (row 0 of `knowhow_table`,
Front family `knowhow`, action `status`): one `call.reply` per `call.asked` of its tool, in the same step.

The answer says that the know-how base is open and lists its actions (F533, F534) and counts the facts House has received, read from
`knowhow.tally`: people (`people.added`, `named`, `email_set`, `removed`, `owners_seeded`), calendar (`calendar.event_set`,
`event_named`, `event_slugged`, `event_removed`, `series_set`, `event_series_set`, `series_removed`), staff roles, notification answers (`notify.opened`,
`rejected`) and texts stored (`io.blob_stored`). So the first release of House can be checked in production: every route
into it delivers. The staff role line adds that roles are set with labour `set_role` (F534: live House has none until an
owner sets them).

The article tools (rows 1 to 7, F533, and 8 to 12, F534) are answered by `knowhow.ask`; this module writes nothing for them. A tool
number past the table, a nonzero `ticket.reserved`, a tail that is not `args_bytes` long or a caller class outside 1..3
answer `Failed: the know-how status is not available.` as an error.

Files: `knowhow_status.h`, `src/knowhow_status_glue.c` (handler, read of `knowhow.tally`, emit), `src/knowhow_status_on.c`
(the answer), `tests/knowhow_status_test.c` (through `lib/rt/evtest` with the tally preset).
