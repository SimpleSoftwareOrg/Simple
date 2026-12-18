# house.articles

A pure module of the house system (F535), run as a shared instance (`house_system.shared`): who may see which know-how article. `cases.gate` decides about
files and can't read `knowhow.book`, which belongs to another subsystem; this book gives it the one fact it needs.

It folds `knowhow.article_set` into the selector `house.articles` (`house_articles_book`, 6,152 bytes): up to 512 articles with their number, newest version
and access (staff or owners). The log has every `article_set`, so nothing has to be filled in. An older or equal version, a wrong record and an article past
the 512th change nothing and are counted in `unapplied`.

| Function | Gives |
|---|---|
| `house_articles_find(book, article)` | the article's row, or `NULL` |
| `house_articles_takes(event, tail_bytes)` | whether an `article_set` is applied at all. `knowhow.keep` asks the same function, so both books always hold the same articles with the same access |

An archived article can still be read and changed, so the book doesn't say whether it is archived.

Tests: `house_articles_test`; `knowhow_keep_fuzz` compares this book with `knowhow.book` after every random record.
