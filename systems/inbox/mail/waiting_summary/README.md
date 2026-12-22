# mail.waiting_summary

Pure state and summary emitter module in `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
It reads selectors `mail.waiting_summary`, `mail.messages`, and `mail.replies`.

## Waiting and reply rules

- A waiting message is a message slot in state `new` (1) or `seen` (2), the same state rule as the `waiting` view;
  `empty` (0), `answered` (3), `dropped` (4), and `removed` (5) do not wait.
- `oldest_received_utc` is the minimum `received_utc` among waiting messages, or `0` when none wait.
- `replies_pending_count` counts non-swept reply slots in state `approved` (2), `ready` (3), or `unknown` (6).
  `drafted` (1), `sent` (4), `failed` (5), `withdrawn` (7), `empty` (0), and swept replies do not count.
- Counts are system-wide over all channels and threads, with no caller or visibility filter.

## Emission

- On `clock.tick`, the summary reflects the state after that tick's retention sweep: due message and reply removals
  up to `MAIL_SWEEP_MAX` (32) and `MAIL_REPLIES_SWEEP_MAX` (32) are excluded.
- It emits `mail.waiting_summary` and `mail.waiting_for_posting` together only when `waiting_count`,
  `oldest_received_utc`, or `replies_pending_count` differs from the last emitted summary, and once on the first tick
  after `rt.started` (a restart), even unchanged.
- At most one `mail.waiting_summary` and one `mail.waiting_for_posting` are emitted per tick.
- Folding `mail.waiting_summary` records the last emitted values and marks one emitted; folding `rt.started` clears
  the emitted flag. An old log without summary entries folds to the same message and reply state and emits once.

## Entry layout

`mail.waiting_summary` (kind 4156, external, fixed 16 B, no tail) and `mail.waiting_for_posting`
(kind 4157, external, fixed 16 B, no tail) have the same layout:

| Offset | Field | Type | Bounds |
|---:|---|---|---|
| 0 | `oldest_received_utc` | `int64_t` | any 64-bit UTC second, `0` when none wait |
| 8 | `waiting_count` | `uint32_t` | `0..1024` |
| 12 | `replies_pending_count` | `uint32_t` | `0..256` |

## State, scratch, and tests

- `waiting_summary_book` is 24 B (`mail_waiting_summary` 16 B plus `emitted_once` and 7 reserved bytes);
  `waiting_summary_state` is 24 B.
- Scratch is 4,096 B: 32 `mail_removal_item` (64 B) plus 32 `mail_reply_removal_item` (64 B).
- `tests/waiting_summary_test.c` covers new, seen, answered, dropped, and removed counts; oldest movement; no emit
  without a change; reply states; approve, unknown, and resolve; restart; old log replay; pinned bytes; scripted day.
- `tests/waiting_summary_fuzz.c` drives messages, replies, ticks, starts, and refold comparison.
