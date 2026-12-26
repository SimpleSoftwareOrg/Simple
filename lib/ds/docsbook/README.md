# docsbook

The state that the events of `lib/mod/docs/catalog` make: every document, its versions, states, links and doubts, and the agreed papers that wait. Pure C,
static memory, no time of its own and no recursion. It is no module and handles nothing; `docsdesk` and `docstie` will hold a `docs_book` and ask it.
It stands here and not beside the catalog because both together are more than the 2,000 lines that one folder may have.

- **One judge for the wish and the fold.** `docs_book_check` says whether a record may be written, with the number of the refusal. `docs_book_fold` asks the
  same function first. A record that it refuses changes nothing and is counted in `passed_over`. So a log written by a program with a mistake cannot break a
  rule, and folding the same records again gives the same bytes.
- **An empty book is all zero.** `limits` are 0 for the whole room. Smaller ones may be set and raised later; an older log then gives the same book.

| Answer | Means |
|---|---|
| 0 | allowed |
| 1 to 21 | the `reason` of `docs.refused` |
| 32 nothing new | a repeat: the same link, change, paper, landing or doubt |
| 33 too early | a document may not leave yet |
| 34 no reason | it is still used, or `why` and `since_us` are not those of the book |
| 35 not hit | the landing does not touch what the text describes |

## The rules

| Rule | Where |
|---|---|
| R1: a version stands on the newest one, else reason 1 | `docs_check_version_set` |
| R2: no document replaces itself, over any number of steps, also over one that has left: reason 5 | `makes_a_circle` |
| R4: a decision with the owner's mark takes a version, state or change only from an owner, and nobody else makes a decision of a marked document: reason 4 | `only_an_owner` |
| Text, title, caller, origin and day of an agreed document are those of its paper | `docs_check_text`, `paper_opens` |
| `cause` 2 to 6 is `how` + 1 of the paper that was settled | `cause_is_known` |

**Where an agreed text goes.** A decision becomes a new document. A design becomes the next version of a design of the same work with the same title that is a
draft or current; `opened` is refused with 21 as long as there is one. When all are replaced or withdrawn it is a new document. A later answer to a question
without a piece of work is a new document too; `docs_book_answer` finds the one before by its question, also when that has left. While that one has the
owner's mark and is a draft or current, or while an earlier answer of an owner still waits, only an owner opens another one. An answer that waited and is older
than the one that came in is refused with 20. The book knows this for the last 4,096 answers; a question that is answered again counts as the newest.

**Which design gives way** (`docs_book_gives_way`): two current designs name one folder. The one for which the state or the link came last stays. The other one
gives way when the item of the newer one is closed, no design of that item waits, and no second file of the same design names the folder. Runbooks never do.

**What a landing hits** (`docs_book_hit`): current designs and runbooks that describe the folder, one above or one below, in the same project, and not when the
newest version came from the same piece of work. The root of the repository counts only in a joined landing.

**What may leave** (`docs_book_leaver`): 7 days after it was replaced or withdrawn, after its piece of work was closed (a decision), or closed with no folder
described (a design). An answer without a piece of work counts as closed with its text. Without a known time, or before the 7 days, a document leaves only when a
place is needed: the book is full, or has fewer free places than papers that wait for room. Digest, version, state, class and what replaced it stay in the list
of all.

**A paper is never lost.** With no place it stands in the list of 1,024 and comes in by its number. When that list is full, `paper_waits` with `why` 3 is
counted in `waiting_in_the_log`, and whoever looks finds it in the log.

## Limits and size

| Table | Rows | Bytes a row | Together |
|---|---:|---:|---:|
| list of all documents | 131,072 | 48 | 6,291,456 |
| its places in the book | 131,072 | 4 | 524,288 |
| documents in the book, with 8 versions each | 4,096 | 1,008 + 40 | 4,292,608 |
| links | 16,384 | 56 | 917,504 |
| texts of links | | | 262,144 |
| reasons | | | 1,048,576 |
| papers that wait | 1,024 | 352 | 360,448 |
| last hand-overs, with their index | 4,096 | 32 + 4 | 147,456 |
| last answers without a piece of work | 4,096 | 32 | 131,072 |

With the last landing and the last 256 commits it is about 14 MB: 6.3 MB for the list of all and 7.7 MB for the book. Whoever holds a `docs_book` plans with that.

- **A year at 350 a day.** Planned are at most 1,200 items a day: 300 bring a design, 30 of them for one of 600 folders, and 50 answers come. The book then holds
  at most 3,350 documents, 81%, and nothing leaves early: 2,160 designs of 8 days without a folder, 630 that hold a folder or will when their item closes, 210
  replaced in the last 7 days, 350 answers of 7 days. The list of all is 90% full on day 337. `docs_book_fill` names the fullest table and its percentage, so that somebody raises the limit in time.
- The oldest reasons go first when their 1 MiB is full; `docs_book_reason` then says that the text stands in the log. The history shows the last 8 versions and
  the number of all.
- `docs_book_replaced_by` and `docs_book_replaces` show at most 32 documents and then `more`.

## What it does not hold

- **Saves.** `text_wanted` and `text_taken` are allowed and change nothing. Open saves, the same save asked twice and the 60 seconds belong to `docsdesk`.
- Whether the text of a digest is in the store, whether a caller may see a document, and the 32 folders a text may name.
- A closing that comes before the first record of its piece of work. The link to the items sends it last.

## Tests

`docs_stories_test` runs the 17 stories of the layout, record by record, with the answer and the state each time. `docs_book_rules_test`, `_papers_test`,
`_answers_test`, `_leave_test`, `_links_test` and `_landed_test` hold the rules above, `_limits_test` each table at its limit and one above, `_year_test` the year.
`docs_book_fuzz` takes random steps and checks after each one R1, R2, R4, the counts, the links, the order of the answers to one question and that a refused record changed nothing.
