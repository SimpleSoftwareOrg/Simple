# knowhow.ask

The handler module of the know-how base (F533 and F534, R-9). It answers the article tools of `knowhow_table` (rows 1 to
12; row 0 is `knowhow.status`'s) from `knowhow.book`, `knowhow.text`, `knowhow.receipts` and `house.roles`, and decides
every right through `house_access_knowhow`. Scratch: `knowhow_ask_scratch`, 221,584 bytes.

| Tool | Who | Answer |
|---|---|---|
| `create_knowhow_article` | staff (`access` owners: owners) | a new article (random number, version 1): `knowhow.article_set` with the text in its tail, the text as one blob (`io.blob_part`, `io.blob_close`, stream `article << 32 | version`) and the reply |
| `update_knowhow_article` | owners | a new version: the fields not given are kept from the current one; no change is refused |
| `get_knowhow_article` | staff | the article (head, version, time and editor, category, access, tags, numbered steps, body) in pages of at most 24,000 bytes with an `offset`; an earlier `version` is read from its blob through `knowhow.version_wanted` |
| `list_knowhow_articles` | staff | 50 a page, filtered by `category`, `tag` (ASCII case ignored), `stale`, `archived` or `to_read` (cannot combine with `archived` true), oldest article first or `newest` change first (ties by higher article number first), with an `offset` |
| `search_knowhow` | staff | `textfind` over each article's text in `knowhow.text`: title hits first, then the most hits, then the order of the book; 20 a page with a snippet |
| `get_knowhow_history` | staff | the kept versions, newest first, with time, editor, size and whether the text was stored |
| `restore_knowhow_version` | owners | reads the old version's blob (`knowhow.version_wanted`), then writes it as a new version flagged restored, with the old hash (`body_stored`, no new blob) |
| `link_knowhow_articles` | owners | `knowhow.linked` from `article` to `target` (`linked` false removes it); at most 16 links an article; a target staff may not see is left out of their `get` |
| `check_knowhow_article` | owners | `knowhow.checked` with the current version and today (the local day of the call's time, the clock's); the article is stale 180 days later |
| `archive_knowhow_article` | owners | `knowhow.archived` (`archived` false brings it back); list and search leave archived articles out, `get` still shows them |
| `require_knowhow_reading` | owners | sets who must read it, whole: `everyone` and `people` (up to 16 different active person numbers of `house.roles`) as `knowhow.readers_set`, `roles` (bar, door) and `positions` (1 to 32) as `knowhow.required_set`; each fact only when its part changes; what is left out is cleared |
| `mark_knowhow_read` | staff | `knowhow.read` of the current version by the caller; a `version` that is not the current one is refused |

Rights: a caller that is not an active person is refused; staff may create articles with access `staff` (the default),
but an owners-only one is refused; every other staff write is refused, with a text naming the action; an owners-only
article is "not found" to staff, exactly like a missing one, in every tool. A change that would change nothing (a link
that exists, a second check the same day of the same version, an archive of an archived article, the same required
reading, a second read mark) writes nothing and says so, without an error.

No roles (F534, lead requirement): live House has no staff roles until an owner sets them, so required reading works
without them: `everyone` or named people. Every reply that shows roles (the required reading of `get` and `require`,
the roles argument's error, the status line of staff role facts) says that roles are set with labour `set_role`.

Stale (F534, owner decision D14): an article is stale when the day of the call is 180 or more days after its last check,
or after the day it was created if it was never checked. No timer is needed: the day comes from the head time of the
call, which the clock driver stamps, so a replay gives the same answer. The knowhow tick and wake bindings of F532 belong
to `declare.rows` (its row declaration cadence) and are not used for this. `list_knowhow_articles` flags `stale`, `archived` and `required reading` at the end of a line and takes `stale` (only
stale articles), `archived` (the archived ones instead of the others), `to_read` (only required reading the caller has
not marked read at the latest version, using `knowhow_ask_asked_of`, refused with `archived` true) and `newest` (orders
by `changed_us` descending, equal times by article number descending, using `knowhow_columns_sort` over
`scratch->matches`). `knowhow_ask_may_see` runs before every filter. List filtering scans `book->count` once (bounded by
512 articles) and reads article text during filtering only when `tag` is set; sorting uses `knowhow_columns_sort`
(iterative heapsort, bounded by `2 * count * log2(count)` comparisons, no text reads). Per-call text-read and
comparison counts are recorded in `scratch->offsets[0]` and `scratch->offsets[1]`. `get_knowhow_article` shows, before
the tags, whether the article is archived, its last check (or "Never checked") and staleness, its required reading,
whether the caller marked the current version read (when it is required of everyone, of the caller by name, of a role
or position, or marked), the readers of the receipt's version (owners only), and the links the caller may see.

Bounds (T1): 16 links an article (the 17th is refused); 2 roles and 32 positions a requirement (bits of `u8` and
`u32`), everyone or up to 16 named people; 64 reader places for read marks, never given back (the 65th person is refused); 512 receipts, one an article. Limits: title 1..160 bytes, body up to 60,000, at most 64 steps of 1..1,000 bytes
(16,000 together), 16 tags of 1..64 bytes without commas (512 together), category 0..255, the four together at most 60,000 bytes, all strict UTF-8 without
control characters (the body allows new line and tab); arguments are refused by name, the first failure wins.

The blob of each version is stored by the host; `io.blob_stored` with outcome OK from the same start and within 60 s of the
version becomes `knowhow.body_stored`. A version whose blob was not confirmed is "not stored" until the next start, which
writes it again (`knowhow_store`): until then its current text is shown from the pool, an earlier one cannot be shown or
restored.

## Data for a page

`list_knowhow_articles` (`knowhow_columns_list_table`, shape `KNOWHOW_COLUMNS_SHAPE_ARTICLE` 2), `search_knowhow`
(`knowhow_columns_found_table`, shape `KNOWHOW_COLUMNS_SHAPE_FOUND` 7) and `get_knowhow_article`
(`knowhow_columns_get_table`, shape 2 with nested lists `text` 3 -> `heading` 4 / `body` 5, and `links` 6) answer page
requests (`rows_looked(conn)`) via `rows_fill_asked`, built by `systems/house/knowhow/knowhow_columns`. Text replies are
unchanged. Other tools have no data fill and return `"not on a page yet"` in page mode; refusals return 0 bytes with
`is_error = 1`.

`get_knowhow_article` also takes `piece` (0 to 4095, mutually exclusive with `offset`, refused when both are given even
as 0). In page mode, `offset` other than 0 is refused (`a page asks for a piece, not an offset`), and only the latest
version in memory is returned (older versions and unready text fail with an error and emit no `knowhow.version_wanted`).
In text mode, `piece` 0 is byte-for-byte identical to no arguments; a piece in steps starts at that step with its number
(omitted when `continued`) followed by the body; a piece in body starts at that piece's byte offset. `knowhow.version_wanted`
carries `offset` only, so `piece > 0` on an uncached older version returns an error.

| Read | Columns |
|---|---|
| `list_knowhow_articles` | `id` (Number, identity, 3, open), `open` (Open, link, 1, open), `title` (Article, words, 1, open), `tags` (Tags, words, 2, open; omitted without tags/text, max 240 bytes then ` ...`), `access` (For, state, 2, open), `access_words` (For, words, 2, open, `words_of` = `access`), `changed` (Changed, day, 2, open), `by` (By, words, 3, staff; `person <id>` when unnamed), `version` (Version, number, 3, open), `check` (Checked, state, 2, open; omitted when fresh and never checked), `check_words` (Checked, words, 2, open, `words_of` = `check`), `read` (Reading, state, 1, open; only when asked of the caller), `read_words` (Reading, words, 1, open, `words_of` = `read`), `for_whom` (Required for, words, 1, open; `everyone`, `you`, `the bar`, `the door`, `some positions`; omitted when none holds) |
| `search_knowhow` | `id`, `open`, `title` (as above), `hits` (Found, number, 2, open; capped at 64), `snippet` (Text, words, 1, open; `...` on cut ends, omitted when no hit remains) |
| `get_knowhow_article` | all 14 columns of `list` (with `version`, `changed`, `by` of the shown version) plus `state` (`archived` or omitted), `state_words` (`Archived` or omitted, `words_of` = `state`), `checked_on`, `checked_version`, `checked_by` (staff; omitted when never checked), `readers` (staff; owner only, receipt version, max 400 bytes then ` ...`), `may_change` (switch), `pieces` (number), `next` (number; omitted at end); inner lists `text` (`id`) -> `heading` / `body` (`id`, `words`) and `links` (`id`, `open`, `title`, `state`, `state_words`, only existing visible targets) |

State keys and words (from one table in `knowhow_columns`): `access` is `owners_only` / `Owners only` or `staff` / `Staff`;
`check` is `not_checked` / `Not checked for 180 days` or `checked` / `Checked`; `read` is `read` / `Read` or `must_read` /
`Must read`; `state` (article and link) is `archived` / `Archived`. Text replies for Claude are unchanged. Left out on
purpose: names and numbers of other required readers, read receipts
for staff, checker/creator for unverified reads, `category`, hidden link targets (no trace of title or number), the
source text of an older version.

Piece planning in `knowhow_columns_put_detail` walks `knowhow_pieces` linearly twice (count + plan up to 40 non-empty
pieces and 2,400 word bytes, then emit), never once per piece. Walked-piece and `plain`-call counts are recorded in
`scratch->offsets[0]` and `scratch->offsets[1]` for `get_knowhow_article`. Pure text writers and piece formatting live
in `knowhow_columns` (`scratch->steps` holds the piece plain buffer, `scratch->tags` holds the formatted `readers`
string; `knowhow_ask_scratch` remains 221,584 bytes).

Files: `knowhow_ask.h`, `src/knowhow_ask_glue.c` (handlers, reads, emits), `src/knowhow_ask_on.c` (the envelope, the
dispatch, `rows_fill_asked`, and the one-line notes), `_rights.c`, `_args.c` (including `piece`), `_draft.c`, `_write.c`
(create, update), `_get.c` (version, offset/piece checks, page-mode latest/memory guards), `_restore.c` (restore and
`version_wanted`), `_stored.c`, `_list.c` (list, history, shared `knowhow_ask_fill_article_row`), `_search.c` (search,
`fill_search_data`), `_show.c` (article text with `piece`), `_text.c`, `_link.c`, `_mark.c`, `_require.c`, `_receipt.c`,
`_about.c` (article metadata lines and `knowhow_ask_fill_article_data`), and `_required.c`. Tests:
`knowhow_ask_write_test.c`, `knowhow_ask_change_test.c`, `knowhow_ask_read_test.c`, `knowhow_ask_mark_test.c`,
`knowhow_ask_receipt_test.c`, `knowhow_ask_golden_test.c`, `knowhow_ask_get_golden_test.c`, `knowhow_ask_data_test.c`
(on `knowhow_ask_data_kit.c`), `knowhow_ask_to_read_test.c`, `knowhow_ask_get_data_test.c`,
`knowhow_ask_get_piece_test.c`, and `knowhow_ask_fuzz.c` (also checking page mode for `list`, `search`, and `get` with
random `piece`), on the kit in `tests/knowhow_ask_bench.c`.
