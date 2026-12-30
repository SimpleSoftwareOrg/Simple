# drafting_book

What `drafting` keeps, and how it is read: the state with its 128 events, 2,048 posts, 4,096 publications, routes and channels.
Pure: no handler, no emitted event, no clock. `drafting` is the only package that writes this state.

- `drafting_book.h`: the state, its limits and the selectors that other packages may call. The selectors and the limits are
  described in [`../drafting/README.md`](../drafting/README.md).
- `drafting_book_fold.h`: what the folds and handlers of `drafting` need besides: finding a slot, taking a calendar fact in the order
  of its source number, the planning window, and which routes match an event or a post.

| File | What it holds |
|---|---|
| `src/drafting_book_find.c` | the post id; the slot of an event, a post or a publication |
| `src/drafting_book_slots.c` | a calendar fact taken or refused, a slot claimed, the kinds an old removal leaves |
| `src/drafting_book_evict.c` | which ended event a full table frees |
| `src/drafting_book_route.c` | the planning window, the order of events, matching routes |
| `src/drafting_book_select.c` | the selectors |
| `src/drafting_book_names.c` | the name of a channel and the title of an event, for a sentence |

The tests are in `../drafting/tests`: they fold real records and read the result here.
