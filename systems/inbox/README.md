# systems/inbox

`systems/inbox` holds inbound message and thread records as a separate system from `systems/posting`.
Inbound text is untrusted input and personal data. Message text never enters any event, state slot, or selector.
Every message refers to its text only by a 32-byte SHA-256 blob hash and a byte count.

Design source: [docs/posting/reading.md](../../docs/posting/reading.md).

## Numbering

System number 8 (after `venue` 1, `money` 2, `outside` 3, `front` 4, `trade` 5, `house` 6, and `posting` 7).
`reading.md` places inbound messages in a separate system and proposes no number, so 8 is the next free slot.

Subsystems:
- `mail` (scope 1) — `catalog` (`inbox.mail`) and `messages` (`mail.messages`).
- `sources` (scope 2) — `catalog` (`inbox.sources`), `telegram_in` (`sources.telegram_in`), and `reviews_in` (`sources.reviews_in`).

## Built so far

- `systems/inbox/mail/catalog` — 14-entry `inbox.mail` catalog (13 own entries plus `clock.tick`), lock file, and tests.
- `systems/inbox/mail/messages` — pure module with state folds, retention sweep, eviction, selectors, tests, and fuzz target.
- `systems/inbox/sources/catalog` — 24-entry `inbox.sources` catalog (16 own entries plus `clock` and `outcall` libraries), lock file, and tests.
- `systems/inbox/sources/telegram_in` — pure Telegram Bot API long-polling module (`sources.telegram_in`), request codec, streaming JSON parser, selectors, tests, and fuzz target.
- `systems/inbox/sources/reviews_in` — pure business profile reviews polling module (`sources.reviews_in`), request codec with token refresh, streaming JSON parser, selectors, tests, and fuzz target.

Not yet built: removable per-text blob driver, reply sending, MCP tool, composition root, and access wrapper.
A later access-control task guards the `mail.messages` selector using the roles and no-oracle rules of
`systems/house/shared/house_access`.
