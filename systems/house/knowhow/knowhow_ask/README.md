# knowhow.ask

The handler module of the know-how base (F533, R-9). It answers the article tools of `knowhow_table` (rows 1 to 7; row 0
is `knowhow.status`'s) from `knowhow.book`, `knowhow.text` and `house.roles`, and decides every right through
`house_access_knowhow`. Scratch: `knowhow_ask_scratch`, 221,584 bytes.

| Tool | Who | Answer |
|---|---|---|
| `create_knowhow_article` | owners | a new article (random number, version 1): `knowhow.article_set` with the text in its tail, the text as one blob (`io.blob_part`, `io.blob_close`, stream `article << 32 | version`) and the reply |
| `update_knowhow_article` | owners | a new version: the fields not given are kept from the current one; no change is refused |
| `get_knowhow_article` | staff | the article (head, version, time and editor, category, access, tags, numbered steps, body) in pages of at most 24,000 bytes with an `offset`; an earlier `version` is read from its blob through `knowhow.version_wanted` |
| `list_knowhow_articles` | staff | 50 a page, filtered by `category` and `tag` (ASCII case ignored), with an `offset` |
| `search_knowhow` | staff | `textfind` over each article's text in `knowhow.text`: title hits first, then the most hits, then the order of the book; 20 a page with a snippet |
| `get_knowhow_history` | staff | the kept versions, newest first, with time, editor, size and whether the text was stored |
| `restore_knowhow_version` | owners | reads the old version's blob (`knowhow.version_wanted`), then writes it as a new version flagged restored, with the old hash (`body_stored`, no new blob) |

Rights: a caller that is not an active person is refused; staff writing is refused; an owners-only article is "not found"
to staff, exactly like a missing one. Limits: title 1..160 bytes, body up to 60,000, at most 64 steps of 1..1,000 bytes
(16,000 together), 16 tags of 1..64 bytes without commas (512 together), category 0..255, the four together at most 60,000 bytes, all strict UTF-8 without
control characters (the body allows new line and tab); arguments are refused by name, the first failure wins.

The blob of each version is stored by the host; `io.blob_stored` with outcome OK from the same start and within 60 s of the
version becomes `knowhow.body_stored`. A version whose blob never came stays "not stored": its current text is still shown
from the pool, an earlier one cannot be shown or restored.

Files: `knowhow_ask.h`, `src/knowhow_ask_glue.c` (handlers, reads, emits), `src/knowhow_ask_on.c` (the envelope and the
dispatch), `_rights.c`, `_args.c`, `_draft.c`, `_write.c` (create, update), `_get.c`, `_restore.c` (restore and
`version_wanted`), `_stored.c`, `_list.c` (list, history), `_search.c`, `_show.c`, `_text.c`; tests
`knowhow_ask_write_test.c`, `knowhow_ask_change_test.c`, `knowhow_ask_read_test.c` (answers by value) and
`knowhow_ask_fuzz.c` (random tools, callers and arguments; every call is answered and its writes fold), on the kit in
`tests/knowhow_ask_bench.c`.
