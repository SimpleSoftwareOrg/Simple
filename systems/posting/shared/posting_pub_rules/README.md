# posting_pub_rules

Pure shared helper for `systems/posting` that holds the publication reason texts, the reason-to-catalog mapping,
and the publication transition rules. It depends on no other package and names no state, event handler, or
catalog symbol; `editorial/publications` re-exports its header through `publications.h`.

## What it does

- `publications_reason_text` maps each `publications_reason` value to one plain sentence.
- `publications_catalog_reason` maps each reason to the editorial rejected code; an unknown reason maps to
  `POSTING_PUB_RULES_REJECTED_BAD_TRANSITION`.
- `publications_check_transition` checks the from-state, to-state, actor, mode, retryable, confirmed and wait
  reason fields of one `publications_transition` against the Publication state table. A person makes a failed API publication live only when it is
  a change (`is_change`) or a post that never left (`is_unsent`).

## Limits and failure cases

- `publications_reason_text((publications_reason)99)` returns `"unknown publication refusal"`; every in-range
  reason returns its table text.
- A null transition or an actor outside 1..3 returns `PUB_REASON_BAD_ACTOR`.
- A worker moving to due or waits_person returns `PUB_REASON_WORKER_FORBIDDEN`.
- Unknown from-state or an invalid target returns `PUB_REASON_BAD_TRANSITION`, `PUB_REASON_LIVE_TERMINAL`, or
  `PUB_REASON_UNKNOWN_LOCKED` as the transition table says.

## State constants

`POSTING_PUB_RULES_DUE_STATE` through `POSTING_PUB_RULES_REJECTED_BAD_RULE` carry the numeric values of the
`editorial.pub_*` states, modes, actors, wait reasons, and rejected codes. `editorial/publications` pins each
value against `editorial_catalog.h` with static asserts.

## Layout

| File | Content |
|---|---|
| `posting_pub_rules.h` | reason enum, transition struct, state constants, and the three function declarations |
| `src/posting_pub_rules.c` | reason tables, transition check helpers, and the three functions |
| `tests/` | `posting_pub_rules_test.c` and `posting_pub_rules_transition_test.c` |

Tests: `posting_pub_rules_test.c` and `posting_pub_rules_transition_test.c`.
