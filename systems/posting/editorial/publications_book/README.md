# publications_book

The `publications_book` type, its records and its read-only lookups.
A helper: it emits no events, has no clock and no writable data. `../publications` keeps one `publications_state`
holding a `publications_book` and owns all folds, transitions and writes.

- `publications_book.h`: the capacities, `publications_refusal`, `publications_job_link`, `publications_book` and its readers.
  `../publications/publications.h` includes it, so existing readers need no second include. `publications_next_of` gives the next valid
  record from `from` on whose post is `post_id`, or `PUBLICATIONS_CAP`; it reads the count once and compares the first eight bytes of the
  id before the whole id, bounded by `PUBLICATIONS_CAP` (4,096) slots per call.

| File | Content |
|---|---|
| `src/publications_book_key.c` | bounded count, slot validation and id lookup over the hash index |
| `src/publications_book_select.c` | lookup by id, slot or post from a position, bounded slices, waiting/unknown views and channel descriptors |
| `src/publications_book_number.c` | whether a message number from an actor counts as typed by a person |

`publications_key` and `publications_unclear` live in `systems/posting/shared/posting_pub_derive`, re-exported via the header.
Each lookup clamps `book->count` to 4,096 and probes the bounded 8,192-slot index, so every scan is bounded by `PUBLICATIONS_CAP`.
