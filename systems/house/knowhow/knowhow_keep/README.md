# knowhow.keep

The fold module of the know-how base (F533 and F534, R-9). It writes nothing; it folds `knowhow.article_set`,
`knowhow.body_stored`, `rt.started`, `knowhow.linked`, `knowhow.checked`, `knowhow.archived`, `knowhow.required_set`,
`knowhow.readers_set` and `knowhow.read` into three selectors that `knowhow.ask` reads.

| Selector | Type | Bytes | Holds |
|---|---|---|---|
| `knowhow.book` | `knowhow_book` | 1,404,952 | up to 512 articles, each with its current category, access, latest version and its last 32 versions (record seq, time, start count, number, editor, part sizes, flags, store state, blob hash) and its marks (F534, 152 bytes: up to 16 links, the last check's day, version and checker, archived, required roles and positions, required of everyone, up to 16 named people who must read it); the id seed, the start count and `unapplied` |
| `knowhow.text` | `knowhow_text` | 2,109,456 | the current text of each article (title, body, steps and tags, joined) in one dense 2 MiB pool, with an entry per article; `dropped` counts texts that did not fit |
| `knowhow.receipts` | `knowhow_receipts` | 8,464 | F534: up to 64 reader places (person numbers, in order of their first read mark) and, per article (up to 512), the version the marks are for and a 64-bit set of the readers who marked it; `unapplied` |

Rules:

- An `article_set` opens an article when its number is new and there is room, else it must carry a version above the
  latest. A full article keeps its last 32 versions: the oldest is dropped. Anything else counts in `unapplied`.
- A version starts waiting for its blob; `body_stored` marks it stored with its hash when it is waiting and its byte count is
  the sum of the version's part sizes.
- The pool keeps the current text only: a new version cuts the old text out, moves the texts behind it down and appends the
  new one. A text that does not fit is dropped (its article stays listed, without searchable text).
- Marks (F534): a link applies when both articles are in the book, they differ, the link is new and the article has fewer
  than 16; an unlink when the link is there (the others keep their order). A check applies to an article in the book with a
  version from 1 to its latest, a checker and a day from 2000-01-01 to 2099-12-31; the last check wins. An archive or its
  undoing applies when it changes the state; required reading by role and position when roles are 0..3 and the pair changes; required reading of everyone or of
  named people (`readers_set`, works with no roles) when `everyone` is 0..1, the 0..16 people are distinct and non-zero,
  the unused places and reserved bytes are zero and the set changes. A new version
  keeps the marks. Anything else counts in `unapplied` and changes nothing.
- Receipts (F534): a read of a newer version than the article's receipt starts it again with that reader only; a read
  of the same version adds the reader; an older version, a repeated mark, a 65th reader or a 513th article counts in
  `unapplied`. Reader places are never given back, so at most 64 people ever mark articles read.
- The id seed is mixed (splitmix64) with the record seq of each `article_set` and `rt.started`, so article numbers are
  random-looking, never reused while the article exists, and the same on every replay. `knowhow_keep_new_id(book, salt)`
  tries 16 candidates and gives 0 when none is free.

Files: `knowhow_keep.h` (types, limits, the read helpers `find`, `version_of`, `latest`, `kept`, `count`, `text_of`,
`room`, `new_id`, `mix`, and since F534 `links`, `linked`, `required`, `receipt`, `reader`, `has_read`, `reader_room`),
`src/knowhow_keep_glue.c`, `src/knowhow_keep_book.c`, `src/knowhow_keep_text.c`, `src/knowhow_keep_pool.c`,
`src/knowhow_keep_find.c`, `src/knowhow_keep_marks.c`, `src/knowhow_keep_receipts.c`, `src/knowhow_keep_seen.c`;
`tests/knowhow_keep_test.c` (the folds by value), `tests/knowhow_keep_marks_test.c` (marks and receipts by value, their
bounds at the limit and one past), `tests/knowhow_keep_fuzz.c` (random facts of every kind; the book, its marks, the pool
and the receipts stay sound), `tests/knowhow_keep_kit.c` (fact builders, also used by `knowhow.ask`'s tests).
