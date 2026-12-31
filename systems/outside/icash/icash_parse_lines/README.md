# icash.parse_lines

The module that turns the answer to an iCash receipt detail call into Trade's `mix.put_receipt_lines` (feature plan R-5, F513).
It runs beside `icash.parse_receipts`, which stays untouched, in Outside's `icash` subsystem.

| Part | Content |
|---|---|
| selector `icash.lines` | a ring of 4 claimed calls: it folds `outcall.go` of service 1 with operation `RECEIPT` or F515's `LINES` (receipt = the go's item id) and closes a call when its `mix.put_receipt_lines` is folded back |
| reads | `icash.lines` and `icash.tills` (the till map of `icash.parse_receipts`, read rather than copied, as the club posts the map only when it changes) |
| handler | `outcall.answered` of a claimed call, answered by the driver with HTTP 200: reads the body inline or from its blob, parses it with `icash_lines` (F511) into scratch, checks the receipt number, and emits one event |
| emits | at most one `mix.put_receipt_lines` (foreign kind 73 of `outside.foreign`) |

The head carries the night (`eutime_night`, base 7200; a receipt with no completion time or a night outside 10957 to 47481 emits
nothing), the register from the tills (door, bar, else other), status, kind, the receipt total when known and the `more` flag. More than 64 lines come in a second part
(`part`, `parts`), up to 128 lines.
Each line keeps its inventory number, quantity in milli, unit and line cents, status, and a tip flag when its inventory number is
the tills' tip item. It never answers `outcall.result`; that stays with `icash.parse_receipts` for `RECEIPT` and `LINES`. A `LINES` answer (F515's backfill) emits the
lines exactly as a `RECEIPT` answer does; only `parse_receipts` treats the two apart (no money put for `LINES`).

| File | Pins |
|---|---|
| `tests/icash_parse_lines_answer_test.c` | one emit per claimed answer; inventory, quantity, prices and the tip flag; door, bar or other by the tills; no tills; a head with no lines; 64 lines in one part, more in two, and the `more` flag past 128 |
| `tests/icash_parse_lines_claim_test.c` | only `RECEIPT` and `LINES` gos of service 1 are kept (not `BACKFILL` nor 13); a `LINES` answer emits its lines; an answer to a go not kept, a failed call or status, a second answer, another receipt, a bad body or no date emit nothing; the ring keeps the last four |
