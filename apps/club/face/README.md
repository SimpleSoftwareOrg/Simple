# apps/club/face

The pages of the club: what their blocks are built from.

## Layout

- `face_hours.h`: the hours, in venue time, at which a phase of the day starts, and at which "tonight" changes.
  Day 12, evening 18, night 23, close 4, morning 7. "Tonight" changes at 07:00; which day that is, is told by `words_shown_day` of `lib/view/words`.
- `approval/`: shapes the `posting.one_yes` row into the `club.approval` card of the `post_approval` block.
- `addresses.c`: the one table of addresses, for the server and, as one expression, for the script of the page: `/`, `/nights`, `/night/{night}`,
  `/night/{night}/money` (the money of one night, for owners; the night page leads there from the income card),
  `/shifts`, `/bar`, `/bar/group/{till}`, `/bar/{till}`, `/knowhow`, `/knowhow/{line}`,
  `/posts`, `/posts/{form}`, `/menu`. `thing` says which links of a list lead to a page, `parent` where Back leads. A new page is a new row, and the line `ADDRESS` in
  `apps/club/clubd/page/club.js` with it; `page_addresses_test` in `apps/club/clubd` compares them.
- `pages.c`: what the pages may show: the entries of the menu (`club_areas`), the reads, values and links a document may name (`club_documents`), and who sees which
  class of column (`club_class_needs`: `open` everyone, all others only owners; `class_needs_test` holds this approved table) with the words for what is left out.
  A page shows nothing to somebody who is not in the people list; a first call through the tools adds that person to the list, and from then on the pages
  treat them as staff (`page_people_test` holds this).
- `screens.list`: the lock, that is, the numbers and names of blocks, pages, settings and sources that are kept for ever.
- `blocks/`, `standard/`: one source file for each block and each page, written by hand.
- `tests/screens.list.held`: the second copy of the lock that the test compares with.
- `tests/lockrules.*`: the reader and checker of the lock, used by the test only.
- `screens/screens_blocks.h`: the words of the blocks and the first arrangement of each page (`lib/view/screenblock`). `screens_blocks_test` proves that each
  sheet is in its normal form and, laid out alone, gives exactly its own blocks, at most 12, with at most 12 reads.
- `tests/invented/`: the invented club of the tests: people, words and family files.

## `screens.list`

It is the screens lock. It does not end in `.lock` because the repository keeps that ending for the lock file of a catalog.

Each line has four words parted by one space and ends with a line feed. There are no empty lines.

| Line | Meaning |
|---|---|
| `family NAME FIRST LAST` | the family `NAME` owns the numbers `FIRST` to `LAST`, for each kind; a further line with the same `NAME` gives it one more range |
| `KIND FAMILY NUMBER NAME` | one entry; `KIND` is `block`, `page`, `setting` or `source` |

A name is 1 to 24 bytes, a lower-case letter and then lower-case letters, digits or `_`, without `__`. The name of a `source` may be
several such names parted by dots (`pos.list_products`), at most 24 bytes together. No block and no page is named `new`, `first`,
`all` or `list`, or begins with `my_`, `list_`, `all_` or `club_`; no block is named `menu`, which is a page, and no block ends in `_` and a
digit, which marks a copy. The block `my_shifts` is the one exception: no person's own page may be called so. A number is 1 to 65,535 without
a leading zero. At most 16 `family` lines and 512 entries; the file is at most 32,768 bytes. Ranges of two `family` lines never overlap, also those
of one family. Within one kind, a number and a name stand once. A number lies in one of the ranges of its family.

A family that has used up its numbers, or a new family, gets a new `family` line with a free range; no number moves. The next free
number is 121.

The limit of 24 bytes for a source name may be raised, never lowered. An instruction reads up to 48 bytes; a longer name finds no
source.

`tools/screenblocks.py write` adds the lines, the same in `screens.list` and in `tests/screens.list.held`. It never changes or removes one.

## One source file for each block

| By hand | Written by `tools/screenblocks.py write`, never by hand |
|---|---|
| `blocks/<name>.json`, `standard/<page>.json` | new lines at the end of the lock and its held copy |
| `gone.json`: renamed and removed blocks, when there are some | `screens/screens_blocks_1.c`: words, settings and pages, the table `screens_blocks` |
| | `drawn/face_blocks_<n>.c`, `drawn/face_blocks.h`: documents and sources of the blocks that have a document; none until the first one |

`tools/screenblocks.py check` says which files would change; the job `checks` of the CI runs it on every change.

- **A block** has `name`, `title` (40 bytes), `says` (80 bytes), `family`, `need` (`["basic"]`, `["own"]`, `["owner"]`, or up to three such as
  `"stock 1"`, with `"any": true` when one is enough), `pages`, `needs_place`, `self_titled`, `quiet`, `settings`, `sources`; when it is one, `card` (the block is one card of its page, with everything of it inside),
  `leads` (two strings, one and many, 1 to 60 bytes each without digits, Markdown signs or full stops; only with `card` true and `self_titled` false),
  `beside` (in a wide window it stands in the right half of a page in halves, see `lib/view/blockpage`), and `aside` (in a wide window it stands
  in the narrow right column of a page in thirds; `next_shift` and `categories` have it, `my_shifts` has `beside`; a block with both is refused
  with a sentence that names the block); with a document
  also `document` (its parts), `weight` (parts, kept bytes, drawn parts), and `join` when several reads become one list. A source of a joined block takes
  its values by `given` (`[["days", "days"]]`: argument, name of the value), and fixed ones by `arguments`; any other block has only `arguments`; the document of a joined block sees one
  source, `name` and `read` of `join`.
- **`broad`** gives a page of one column 840 in place of 720 from 1,200 on (below, every page has 840); `month` has it, because the calendar writes the names into the days only from 784 on.
- **`narrow`** beside `document` is for a window below 600 points: its parts take the place of those with the same `id`, or are new; a part that
  then stands nowhere is left out. It must show the same columns as `document`, so the rights and the reads of a block never depend on the
  window. A row of a night or a post has two lines there: the name, and under it the day and the state. `weight` is that of the heavier one.
- **`pressed`** beside `document` takes its place in the same way while the buttons of the know-how are on (`PAGE_PRESS`), for words that are true
  only then: "Must read" says how a person says that an article is read.
- **A setting** has `key`, `title`, `counts` (the counted things: "nights"), `first`, and `least`, `most`, `step`, or `choices`, or `read`.
- **A source** has `name`, `read`, and when needed `arguments`, `rows`, `from` (argument, source, column), `also`, `only`, `extra` (left out in silence for whoever may not read it). The row of a read `a.b` is
  `club_look_a_b` in `looks.h`.
- **`words`** of a source, or of the `join`: what the block says when there is nothing, or when something cannot be read: `name`, `area`, `calm`, `one`,
  `many`, `more`. `calm` is one text or a list of 1 to 6 cases, and the first one that fits is shown: `{"when": "viewer", "text": ...}` (`viewer`: a login that
  is no person, `closed`: no role that reads posts, `tonight`: the person works tonight), `{"setting": "later", "is": "1", "text": ...}`, and last
  `{"text": ...}` alone. `${days}` in a text is the value of that setting. The cases choose words only; who may read what is decided by the server.
- **A page** has `name`, `title`, `family`, `need`, `most`, and `sheet`, its lines in the order `order`, `set`, `size`.
- `since` in the table is, for a block, the place of its line among the blocks of the lock, and for a page the number of blocks when it came.
  A block without a document has the weight 0, 0, 0.
- The words stand here as long as only the pages read them. When a system answers with them too, they move below `systems/`, which may take nothing
  from `apps/`: `WORDS` in the tool is the one place to change.
- No file holds a number of a block, page, setting or source. The tool takes it from the lock, or the next free one of the family; settings are
  shared by all blocks and belong to the family `screens`.
- **Two branches with a block each:** the lock and the written files stop the merge, or the rebase. Take the lock of `main`,
  `git checkout origin/main -- apps/club/face/screens.list apps/club/face/tests/screens.list.held`, run `write`, which gives your block the next
  number, and commit. The tool refuses a lock with the marks of a merge, one in which a number of `origin/main` has moved or stands for
  another name, and one without a line that the branch took over from `main`; without git it has only the held copy to compare with.

## What the test sees, and what it does not

The test is red when a line of the held copy is not in the lock (removed or renumbered), when the lock has a line that
the held copy does not have, when the same lines stand in another order, and when a line breaks a rule above. The order
counts because the place of a block line in the list is the number a build knows it by.

It cannot see a change made in both files at once: the test has no older version to compare with. A reader of the pull
request has to look for removed or changed lines in the two files. It does not
check that a name of the lock is used by a block or a page.

The ranges may be changed until a stored sheet can name a block.

What a page may do stands in the package `deeds`.

## The reads of a day (`looks.h`, `face_collect_day.h`)

`calendar.c` and `shifts.c` hold the row of each read a page may show (`face_look`, see `lib/view/face`). `face_collect_day` runs one of them over the
states the caller hands in by name; it looks only, and keeps nothing. No right is decided here: that is done before a read is asked.

| Read | Arguments of a page | Means |
|---|---|---|
| `calendar.night` | `night`, required | the night of that day |
| `calendar.upcoming` | `limit` 1 to 50 | at most so many rows, never more than the page asks for |
| | `later` 0 or 1 | 0: from the day shown as tonight on; 1: only the days after it; left out: all, also a party that began before and still runs |
| `shifts.mine` | `night` | the shifts of that one night |
| | `days` 1 to 62 | so many nights from the one shown as tonight, and first a shift that still runs since the night before |
| | neither | from now on, without words about what still runs |

`later`, `night` and `days` are for pages only: no action takes them.

`tonight_drawn` says that the page shows tonight in full. Then `days` counts from the next night, and before it stands only what the block of tonight
does not tell: a shift that is not over and whose event was removed, or began the night before and does not take place or has ended.

One of these answers is joined before it is drawn: `night/` makes one night of the calendar and the own shifts (`club.night`). The own shifts come as they
are: `leads` marks the first shift that takes place, `next` asks for the one shift after tonight, and the documents choose the card and the words.

False, and so "could not be read just now": a state that is missing or has another size, also the texts of the events; an argument of the wrong kind or
outside its limits; two of `night`, `days` and `next` together; nobody who asks; an answer without room. `shifts.mine` always gets the place to look for shifts that
overlap, so its note is never missing without a word. `calendar.upcoming` and `shifts.mine` go on after a row; the others say `gone`.

## The reads of the bar (`bar.c`, `face_collect_bar.h`)

`face_collect_day` hands these six on to `face_collect_bar`. They read the states `pos.menu` and `recipes.book`.

| Read | Arguments of a page | Means |
|---|---|---|
| `pos.list_categories` | `group` | that one group; left out: all groups by name, those with nothing on sale after the others, 40 at most, and it goes on after a row |
| `pos.list_products` | `category`, required | what is on sale in one group, 40 at most, and it goes on after a row |
| `pos.product` | `product`, required | one product, with a note when it is not on sale, gone, or a change waits. A page only, no action |
| `pos.check_changes` | none | what waits for the till or was refused, in sentences; read for an owner only, and `false` for anybody else |
| `pos.waiting_groups` | none | the groups that wait for the till or were refused: what was asked, and the till's reason; for an owner only. A page only, no action |
| `recipes.get` | `product`, required | the recipe of the same product |

A thing is written as in Claude: the number of the till, or `new-` and the number of the menu while the till has not given one. The menu finds its
own entry by it. **The recipe is always looked up by the number the till gave to that entry, never by the entry's own number**: the two count apart,
and one drink's number is another one's entry. An address with `new-` keeps leading to its product after the till gave a number; the links on the page
then use the number. `face_bar_join_test` holds this for crossed numbers, for a product without a number and for one
whose recipe was written before it got one.

An unknown thing is an empty answer, and the block says so in words. The price is the one the till has, never the one that waits. A product the till
does not have yet shows no price. Whoever is no owner gets the same bytes whether a price waits, was refused, or neither.

`face_bar_title(from, ask, is_group)` reads `pos.menu` with `view_products_group_from_text` + `items_category_describe` (skipping `POS_CATEGORY_FLAG_GONE`,
agreeing with `items_group_name` for every listed group) or `view_products_product_from_text` + `items_item_view`, returning empty when missing, invalid,
gone or unnamed. `products` sets `card: true` and `self_titled: true` without `group_name`, so the group name appears only as the page heading and the
block draws no second heading above its card. `product` drops `drink_name`, draws `price` with `juiSize: "title"` (bare `Text`, because `pos.product` has no
0-or-1 list for `price`), shows `notes` quiet and `waits` (class `money`, owner/viewer only) in `juiTone: "warning"`, puts the recipe (`parts` with
`${name}, ${amount}` button label and `plain`) in one plain card headed `Recipe`, and leaves no
card when there is no recipe.

## The reads of the know-how (`knowhow.c`, `face_collect_knowhow.h`)

`face_collect_day` hands these two on to `face_collect_knowhow`. They read the states `house.roles`, `knowhow.book`, `knowhow.text` and
`knowhow.receipts`. Who may read which article is decided in `knowhow_keep`, by the same rule as for Claude.

| Read | Arguments of a page | Means |
|---|---|---|
| `knowhow.list` | `to_read`, 0, 1 or 2 | the articles in use for this person, the latest change first, 40 at most, and it goes on after a row; 1: only what this person must read and has not confirmed; 2: everything else (all of 0 without those of 1) |
| `knowhow.get` | `article`, required | one article, as `105`, or from its line 17 on, as `105.17`; `105.17.2` when the reading began in version 2 |

`reading/` shapes `knowhow.list` (`to_read = 1`) into `club.reading` (headline plus rows, omitted when empty) for `must_read`, and shapes `knowhow.get` into `club.article` (optional cards for text, asked-with-button, and links) for `article`.

An article that is hidden from this person gives the same bytes as one that does not exist. An archived one is in no list, but its page still opens
and says so. When `may_press` is off (or for the viewer), the page writes nothing: a reading is confirmed by telling Claude, and the article names the number and the version to say. When `may_press` is on for a person and the receipt book has room, the `article` block shows on the last page `I have read this` (with `_press`: `tap`, `thing`, `seen`) above the links, `You are asked to read this.` when required, or `You have read this version.` once marked read.
`face_know_blocks_test` follows "Read on" through an article of 200 lines and finds each line once.

## The reads of the posts (`posts.c`, `face_collect_posts.h`)

`face_collect_day` hands these on to `face_collect_posts`. They are for pages only, no actions, and nobody but an owner may ask them.
`/posts` and `/posts/{form}` are for owners; for everybody else these addresses are like any address that does not exist (`page_posts_test`).

| Read | Arguments of a page | Means |
|---|---|---|
| `posting.not_sent_posts` | `limit` 1 to 40 | the posts that were not sent although their event is ahead, each with why and what to tell Claude, and it goes on after a row |
| `posting.waiting_posts` | `limit` 1 to 40 | the posts that wait for somebody, as `waiting` of Claude, the nearest event first, and it goes on after a row |
| `posting.key_store` | `show` 0, 1 or 2 | the card about the keys for posting (`keycard/`): what is wrong, that all is fine, or what stops posts now; owners only, never the look-only login |
| `posting.planned_posts` | `limit` 1 to 40 | the posts that go out by themselves, the next one first, and it goes on after a row |
| `posting.one_post` | `post`, required | one post with its text, pictures and places |
| `posting.one_yes` | `post`, required | one post's approval row, with the words of its state |

Posting has roles of its own. An owner without one gets an empty answer, never a row, as Claude tells that owner nothing about posts; the page says
so in one sentence. A state that is missing is `false`, also the one of the roles. What is left out of the rows stands in `posting_sheets`. The scratch of these reads
is 343 KB, the largest one in `face_day_scratch`.

The pages: `posts` has the blocks `posts_waiting` (leading card), `posts_not_sent` (quiet card, title "Not sent") and `posts_planned` (quiet card), each as one borderless `juiRows` line per row
(night and optional channel when more than one channel is present, `title_short`, toned state or planned time, reasons in their list, plus warnings when present); `post` has
the block `post` (three cards: first the state with its icon and tone, the channel, the times, the warnings, what cannot be read here and the facts, among
them the next step; then the text; then what else there is to say: about, pictures, places, notes and hints) and the block `post_approval` (the approval of
`posting.one_yes` shaped by `club.approval`: the state in words, who approved it and when, and the clause when it ended; with no row it says `Not known who approved this.`). They only show; nothing
on them approves or changes a post, and the words for Claude stand beside. An owner without a role in posting gets the sentence how to get it: the case `closed` of `words` in the block's file. `face_reads_posts` tells which. For
that owner the page `posts` keeps only `posts_waiting`, so that no empty list says something that is not known (`clubd_plan_posts`).

## The states of a read (`face_states.h`)

Each read names the states it asks for. The server derives from it which systems a page depends on, and refuses a state that is not named
(`page_bar_test`).

## What the look-only login gets (`reach/face_blocks_at.h`)

It gets a block only when every read of the block is on its own list (`front_needs.viewer`). A read that is not found, or a source without a read, closes
the block with its title and frame, and nothing of it is read. The rule covers reads, not columns: a card with a column of the class pay, or a figure pay
can be worked out from, needs a second check of its columns.
A block without a read passes; if it says something not meant for this login, it has to be closed by hand (today only `links`, which has its
own check).
