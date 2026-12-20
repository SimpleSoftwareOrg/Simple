# posting.system

The system declaration of `posting`, system 7 of Simple.
It currently declares the single subsystem `editorial` (slot 1); `channels` (slot 2), `watch` (slot 3), and
`assist` (slot 4) will be added by later tasks.
No application links `posting_system` yet.

| Part | Content |
|---|---|
| subsystem `editorial` (slot 1) | `posts`, `publications`, `schedule`, `editorial_rules` (4 instances; catalog `posting.editorial`, 43 entries, library `clock`) |
| foreign catalog | none yet (`NULL`) |
| shared | none yet (`NULL`) |
| inputs (25) | `clock.tick`, `draft_wanted`, `edit_wanted`, `approve_wanted`, `reject_wanted`, `withdraw_wanted`, `stale_wanted`, `schedule_wanted`, `pub_due_wanted`, `pub_flight_report`, `pub_live_report`, `pub_failed_report`, `pub_unknown_report`, `pub_wait_report`, 8 `rule_*` settings, `channel_set`, `channel_desc`, `missed_limit_set` |
| outlets (1) | `clock.wake` |
| budgets | `step_bytes` 65,536, `inbox_bytes` 16,384, `inbox_inputs` 8 |

## Wiring

- `posts` handles post requests and reads `editorial.posts` and `editorial.rules` (enforcing restricted terms,
  forbidden prices, and valid UTF-8 at approval).
- `posts` hands valid `schedule_wanted` and `pub_due_wanted` checks to `schedule` and `publications` through
  internal events `editorial.schedule_checked` and `editorial.pub_due_checked`.
- `schedule` handles `editorial.schedule_checked` and `clock.tick`, emitting `editorial.post_scheduled`,
  `editorial.pub_due`, `editorial.post_missed`, `editorial.rejected`, and `clock.wake`.
- `publications` handles `editorial.pub_due_checked` and the five `pub_*_report` events.
- `editorial_rules` folds the eight `editorial.rule_*` setting events.

## Tests

- `tests/posting_system_test.c` — declaration and budgets by value, strict and bench plan builds, step bounds,
  every allowed move and every refused move of the Post and Publication state tables in `docs/posting/records.md`.
- `tests/posting_flow_test.c` — simulated clock ticks emitting exactly one `editorial.pub_due`, restart refold
  firing nothing twice, restricted-term and forbidden-price approval blocks, overdue `editorial.post_missed`, and
  idempotent duplicate `pub_due_wanted`.
