# systems/inbox/sources/reviews_shared

Pure stateless helpers shared by the review modules of `systems/inbox/sources`. It has no state, no I/O, no clock,
and no events. It checks whether bytes form a lawful review id path segment and extracts the review id from a
review's `accounts/<account>/locations/<location>/reviews/<id>` name. It writes the account and location numbers into a
request path and builds the token request both review modules send.

## Rules

- A lawful path segment is 1 to 128 bytes of letters, digits, `-`, `.`, `_` or `~`, and is neither `.` nor `..`.
- `reviews_shared_name_id` accepts a name only when it starts with the configured account and location prefix
  (`accounts/<account>/locations/<location>/reviews/`) and its remaining tail is a lawful segment.
- `reviews_shared_number_ok` accepts 1 to 32 digits and nothing else.
- `reviews_shared_token_build` names `GBP_CLIENT_ID`, `GBP_CLIENT_SECRET` and `GBP_REFRESH_TOKEN`, the keys of the Google
  posts, and captures `access_token`.
- The prefix buffer holds at most 96 bytes; longer account or location values fail closed.

## Files

- `reviews_shared.h` — public declarations and limits.
- `src/reviews_shared.c` — segment check and name extraction.
- `src/reviews_shared_token.c` — the token request.
- `tests/reviews_shared_test.c` — boundary, prefix, account, location, and extraction tests.
- `tests/reviews_shared_token_test.c` — number and token request tests.

Tests: tests/reviews_shared_test.c, tests/reviews_shared_token_test.c, tests/rshared_edges_test.c; fuzz: tests/rshared_fuzz.c.
