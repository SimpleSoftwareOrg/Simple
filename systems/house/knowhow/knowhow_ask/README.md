# knowhow.ask

The handler module of the know-how base (F533 and F534, R-9). It answers the article tools of `knowhow_table` (rows 1 to
12; row 0 is `knowhow.status`'s) from `knowhow.book`, `knowhow.text`, `knowhow.receipts` and `house.roles`, and decides
every right through `house_access_knowhow`. Scratch: `knowhow_ask_scratch`, 221,584 bytes.

| Tool | Who | Answer |
|---|---|---|
| `create_knowhow_article` | staff (`access` owners: owners) | a new article (random number, version 1): `knowhow.article_set` with the text in its tail, the text as one blob (`io.blob_part`, `io.blob_close`, stream `article << 32 | version`) and the reply |
| `update_knowhow_article` | owners | a new version: the fields not given are kept from the current one; no change is refused |
| `get_knowhow_article` | staff | the article (head, version, time and editor, category, access, tags, numbered steps, body) in pages of at most 24,000 bytes with an `offset`; an earlier `version` is read from its blob through `knowhow.version_wanted` |
| `list_knowhow_articles` | staff | 50 a page, filtered by `category` and `tag` (ASCII case ignored), with an `offset` |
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
to `declare.rows` (its row declaration cadence) and are not used for this. `list_knowhow_articles` flags `stale`,
`archived` and `required reading` at the end of a line and takes `stale` (only stale articles) and `archived` (the
archived ones instead of the others); `get_knowhow_article` shows, before the tags, whether the article is archived, its
last check (or "Never checked") and staleness, its required reading, whether the caller marked the current version read
(when it is required of everyone, of the caller by name, of a role or position, or marked), the readers of the receipt's version (owners only), and the links the caller may see.

Files of an article (F535): the gate of the case files (`cases_gate`) decides who may open one, by the article's access. The rule for a view that
is already open is the same for the files of cases and of articles:

- An open view of a file ends as soon as its person may no longer see the file. It ends at once when the file or its case is removed, when a
  grant is taken away, when the person is taken off the list or gets a new email, and when somebody who is no longer an owner has no other
  right to the file. It ends about a second later when an article becomes owners-only, and a minute after midnight when a grant ended with
  its day. A check that finds no view to end writes nothing to the log.

Bounds (T1): 16 links an article (the 17th is refused); 2 roles and 32 positions a requirement (bits of `u8` and
`u32`), everyone or up to 16 named people; 64 reader places for read marks, never given back (the 65th person is refused); 512 receipts, one an article. Limits: title 1..160 bytes, body up to 60,000, at most 64 steps of 1..1,000 bytes
(16,000 together), 16 tags of 1..64 bytes without commas (512 together), category 0..255, the four together at most 60,000 bytes, all strict UTF-8 without
control characters (the body allows new line and tab); arguments are refused by name, the first failure wins.

The blob of each version is stored by the host; `io.blob_stored` with outcome OK from the same start and within 60 s of the
version becomes `knowhow.body_stored`. A version whose blob was not confirmed is "not stored" until the next start, which
writes it again (`knowhow_store`): until then its current text is shown from the pool, an earlier one cannot be shown or
restored.

Files: `knowhow_ask.h`, `src/knowhow_ask_glue.c` (handlers, reads, emits), `src/knowhow_ask_on.c` (the envelope, the
dispatch and the one-line notes), `_rights.c`, `_args.c`, `_draft.c`, `_write.c` (create, update), `_get.c`, `_restore.c`
(restore and `version_wanted`), `_stored.c`, `_list.c` (list, history), `_search.c`, `_show.c`, `_text.c`, and since
F534 `_link.c`, `_mark.c` (check, archive), `_require.c`, `_receipt.c` (read), `_about.c` (the lines of `get`) and
`_days.c` (today, stale, days), `_required.c` (the required reading decided, written and shown as text); tests `knowhow_ask_write_test.c`,
`knowhow_ask_change_test.c`, `knowhow_ask_read_test.c`, `knowhow_ask_mark_test.c`, `knowhow_ask_receipt_test.c` (answers
by value) and `knowhow_ask_fuzz.c` (random tools, callers and arguments, with targets and a jump of 180 days; every call
is answered and its writes fold), on the kit in `tests/knowhow_ask_bench.c`.
