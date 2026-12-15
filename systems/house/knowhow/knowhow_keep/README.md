# knowhow.keep

The fold module of the know-how base (F533, R-9). It writes nothing; it folds `knowhow.article_set`, `knowhow.body_stored`
and `rt.started` into two selectors that `knowhow.ask` reads.

| Selector | Type | Bytes | Holds |
|---|---|---|---|
| `knowhow.book` | `knowhow_book` | 1,327,128 | up to 512 articles, each with its current category, access, latest version and its last 32 versions (record seq, time, start count, number, editor, part sizes, flags, store state, blob hash); the id seed, the start count and `unapplied` |
| `knowhow.text` | `knowhow_text` | 2,109,456 | the current text of each article (title, body, steps and tags, joined) in one dense 2 MiB pool, with an entry per article; `dropped` counts texts that did not fit |

Rules:

- An `article_set` opens an article when its number is new and there is room, else it must carry a version above the
  latest. A full article keeps its last 32 versions: the oldest is dropped. Anything else counts in `unapplied`.
- A version starts waiting for its blob; `body_stored` marks it stored with its hash when it is waiting and its byte count is
  the sum of the version's part sizes.
- The pool keeps the current text only: a new version cuts the old text out, moves the texts behind it down and appends the
  new one. A text that does not fit is dropped (its article stays listed, without searchable text).
- The id seed is mixed (splitmix64) with the record seq of each `article_set` and `rt.started`, so article numbers are
  random-looking, never reused while the article exists, and the same on every replay. `knowhow_keep_new_id(book, salt)`
  tries 16 candidates and gives 0 when none is free.

Files: `knowhow_keep.h` (types, limits, the read helpers `find`, `version_of`, `latest`, `kept`, `count`, `text_of`,
`room`, `new_id`, `mix`), `src/knowhow_keep_glue.c`, `src/knowhow_keep_book.c`, `src/knowhow_keep_text.c`,
`src/knowhow_keep_pool.c`, `src/knowhow_keep_find.c`; `tests/knowhow_keep_test.c` (the folds by value),
`tests/knowhow_keep_fuzz.c` (random facts; the book and pool stay sound), `tests/knowhow_keep_kit.c` (fact builders, also used
by `knowhow.ask`'s tests).
