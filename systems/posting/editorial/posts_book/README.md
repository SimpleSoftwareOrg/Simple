# posts_book

What `posts` keeps, and how it is read: the state with its 2,048 posts, their texts and notes, and the pictures of 64 events.
Pure: no handler, no emitted event, no clock. `posts` is the only package that writes this state.

- `posts_book.h`: the state, its limits and the selectors that other packages may call. The selectors, the content hash and the
  rules for making room are described in [`../posts/README.md`](../posts/README.md).
- `posts_book_fold.h`: what the folds and checks of `posts` need besides: finding a slot, the hashes of a stored post, whether an
  approval still holds, the picture row of an event, and taking a list of pictures. It knows no event of the calendar: `posts` folds those.

| File | What it holds |
|---|---|
| `src/posts_book_select.c` | the selectors, the slot of a post, a free slot |
| `src/posts_book_hash.c` | the hash of a stored post and whether its approval holds |
| `src/posts_book_rows.c` | finding the picture row of an event, and the hashes that depend on it |
| `src/posts_book_evict.c` | which picture row makes room for a new one |
| `src/posts_book_pictures.c` | the pictures of a post, also of a composed one |

`posts_find_slot` scans at most `POSTS_CAP` (2,048) entries, checks the state first and compares the first eight bytes of the post id before
the whole id. `tests/` checks limits, order and damaged states on a state filled by hand. `../posts/tests` fold real records and read the result here.
