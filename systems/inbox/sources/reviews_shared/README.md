# systems/inbox/sources/reviews_shared

Pure stateless helpers shared by the review modules of `systems/inbox/sources`. It has no state, no I/O, no clock,
and no events. It checks whether bytes form a lawful review id path segment and extracts the review id from a
review's `accounts/<account>/locations/<location>/reviews/<id>` name.

## Rules

- A lawful path segment is 1 to 128 bytes of letters, digits, `-`, `.`, `_` or `~`, and is neither `.` nor `..`.
- `reviews_shared_name_id` accepts a name only when it starts with the configured account and location prefix
  (`accounts/<account>/locations/<location>/reviews/`) and its remaining tail is a lawful segment.
- The prefix buffer holds at most 96 bytes; longer account or location values fail closed.

## Files

- `reviews_shared.h` — public declarations and limits.
- `src/reviews_shared.c` — segment check and name extraction.
- `tests/reviews_shared_test.c` — boundary, prefix, account, location, and extraction tests.

Tests: tests/reviews_shared_test.c, tests/rshared_edges_test.c; fuzz: tests/rshared_fuzz.c.
