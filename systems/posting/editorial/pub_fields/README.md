# pub_fields

Whether the fields of one publication event are inside their limits, before it is checked or folded: channel, actor, revision, attempt, mode,
reason, lengths, reserved bytes. A helper: no events, no state, no clock. `../publications` uses it. `tests/` checks the limits from both sides.

`src/pub_fields.c` also pins the states, modes, actors, reasons and lengths of `posting_pub_rules` and `posting_pub_derive` against
`editorial_catalog.h` with static asserts.
