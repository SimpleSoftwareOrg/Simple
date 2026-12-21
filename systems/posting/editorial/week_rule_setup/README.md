# editorial.week_rule_setup

Pure dispatch module for the `week_batch_add` and `week_batch_remove` kinds of `posting_rule_set` in
`systems/posting` subsystem `editorial`. It exists because the owner setup handler already declares the maximum
of 20 emit rows, so the two week-batch rule kinds have their own `call_asked` handler with three emits.

## Behavior

- Accepts only `call_asked` with tool index `18`, a person caller (`1..3`), and the editorial scope address.
- Requires an active seeded owner through `editorial.setup_owners` and `posting_setup_is_owner`.
- Parses a JSON object with exactly `kind` (`week_batch_add` or `week_batch_remove`) and `channel` (`1..16`).
- `week_batch_add` requires a valid timezone rule and refuses a duplicate; `week_batch_remove` refuses when the
  flag is not set. It emits `editorial.rule_week_batch_set`, one `editorial.setup_audited` (setting kind `18`),
  and one `call.reply`.
- Refusal texts: `Refused: week_batch_add or week_batch_remove needs channel 1..16.`,
  `Refused: set timezone rule before enabling week batch.`,
  `Refused: week batch rule is already on.`, `Not found: week batch rule is not set.`,
  and the standard owner refusal.

## Limits and failure cases

- Argument buffer: 8,192-byte arena and 1,024-byte text buffer in module scratch.
- Unknown keys, missing fields, out-of-range channels, non-string kind, and invalid JSON are refused with one
  audit row and one error reply.
- No state, no writable static data, no allocation, no I/O, no clock read.
