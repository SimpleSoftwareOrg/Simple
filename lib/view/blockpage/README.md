# `blockpage`: a page of up to twelve blocks, its menu and its head

A pure module: no clock, no files, no rights, no address of its own. The caller has done the reads and knows the person. It hands in one block after
the other; out come the lines that a renderer reads. A page of one document is still written by `screenframe`.

## Use

1. `blockpage_open(build, page)` takes the words of the page, its menu, its notes and what the browser shows now. False means: send nothing.
   Only these make it false: more than 12 blocks, nobody named, and an address of the page, a surface or a stamp that is not sound.
2. `blockpage_put(build, index, block, scratch)` for each block, in order. The document, the rows and the scratch are free again when it returns:
   only text and its weight stay. So no page ever needs all its documents in memory at once. The same index again replaces that block, and
   **the later ones have to be put again**. False means a wrong order or a scratch under `BLOCKPAGE_SCRATCH_BYTES`; then nothing has changed.
3. `blockpage_close(build, lines, scratch)` answers with a verdict:

| Verdict | What the caller does |
|---|---|
| `FITS` | sends `lines`; keeps `build->room`, `build->surface` and `build->stamp` beside the page in the browser |
| `SHORTER` | puts the blocks from `end.block` on again, and closes again; no list is longer than `end.rows` now |
| `FOLD` | puts the blocks from `end.block` on again, and closes again; that block is a line now |
| `SPOILT` | sends an error; a wrong order, or a scratch or a buffer for the lines that is too small |

After at most 4 times `SHORTER` and 12 times `FOLD` there is an answer. A caller needs no counter of its own.

`blockpage_finished(build, body, scratch)` stands in place of all blocks: a question or a form that somebody else has written. Its parts and
everything they point to begin with `c_`; `c_body` is drawn in the middle and `c_foot`, when announced, where the menu would be. There is no menu.
False means that this body is not sound or too long; `blockpage_close` still writes the page, with its head, its menu and one sentence. Validation and
writing of the body live in `lib/view/blockpage/body/`.

## A block

- **Key**: `b`, a number of 1 to 5 digits without a zero in front, and for a copy `x2` to `x9`. Everything a document names gets it in front: the part
  `list` becomes `b12__list`, the path `/waiting/rows` becomes `/b12/waiting/rows`, also inside `${...}` (`lib/view/blockpage/rename/`). A path without a slash is one of the row and
  stays. Names of the frame begin with `_`, names of a document hold no `__`, so no two can be equal.
- **A block that fails does not take the page with it.** No document or a wrong number of sources: in its place stands
  "Close the night: could not be shown just now. Load the page again." It keeps its name `_b12`. Only a key that is wrong or taken gives `_line__<place>`.
- **A block that is too heavy folds, not its neighbours.** Too heavy is a block that cannot stand beside the head and the menu alone, with 3 rows of
  each list, or that has a text the renderer refuses. Only when every block fits by itself and the sum does not, they fold from the last one up, the first
  one last. When not even twelve lines fit, as many stand as there is room for, and the last line says "The rest of this page is too long to be shown
  here now."
- A **folded** block is its `line` and, with an address, *Open*. It needs no document.
- A **quiet** block with nothing to show is not drawn; the last line names it: "Nothing now: Close the night, Please read." A source that failed or is
  denied is not nothing. With `BLOCKPAGE_QUIET_UNNAMED` the last line does not name it either: for a block that only speaks when something is wrong.
- **All sources denied**: the title and who can give access, folded or not. No foot, no "New", no line, no *Open*, no
  path of a source and no count goes out. With the page's `closed` those words and the area stand there, and no owner is
  named. Without its document it is "You do not have access to <area>. <Owner> can give it to you." (or "this" without an area, and "Ask an owner of the club." without an owner name).
- `ends_here` has a bit for each source whose list ends with the rows handed in: behind the last of them the rest is named, without the button.
- `plain` has a bit for each of the first 64 parts: a button with one becomes its words alone, without an
  `arrowForward` inside it. It is for a link to a page this person may not open.
- `missing` is one sentence about what is left out of the block, such as a column this person may not see. It stands with the states, is data, and a quiet
  block that has one is drawn. A denied block does not say it.
- The title, the foot and the line are data (`/b12/_title`, `_foot`, `_line`, `_open`), so other words leave the page as it is.
  `mark` puts "New", "Moved" or "Changed" behind the title; a block with a title of its own gets the word on a line of its own above it (`_b12__mark`).
  `self_titled` leaves the title to the document. With `counts` (unless denied, folded or `self_titled`),
  the heading is `Row` (`_b12__head`) of the title `Text` (`_b12__title`, `weight` 1) and a quiet `Text` (`_b12__count`, `juiTone` `quiet`,
  `juiVerbatim` true) bound to `/b12/_count`, holding the count of `sources[0]` rows and of those `before` them on earlier pages (with `+` when `cut`), or `""` when empty or unread.
  The count is data only, so changing rows and count refreshes in place with the same stamp.
- **A card** (`card`): everything of the block is inside one `Card` (title or head, states, document, "Show 3 more", foot): `_b12` is the `Card`, `_b12__in`
  the `Column` of the block. A quiet one keeps `_b12` as the `Column` over `/b12/_seen` with `_b12__body` as the `Card`, so with nothing to show there
  is no card and no empty frame. A line (folded, or it failed) is a card too.
- **A leading block** (`leads`, two strings `{one, many}` together with `card` and not `self_titled`): `_b12` (or `_b12__body` when quiet) is a `Column`
  over `_b12__lead`, `_b12__calm`, and `_b12__boxes`. `_b12__lead_title` renders `# <N> <one|many>` (or `# More than <N> <many>` when a source is cut with
  unknown rest), `_b12__calm_t` renders the first source's calm sentence verbatim when all sources are read and empty, and `_b12__card` is a `Card` whose
  `juiTone` is bound to `/b12/_tone` (`"warning"` when all sources are read with sum > 0, else `""`) holding `_b12__heads` (the title when a source failed,
  is unread, or was refused while another was not) plus states, document, and foot. `counts` is omitted for leading blocks. The parts never depend on data,
  so changing from 4 to 3 or 0 keeps the stamp. Denied or folded leading blocks render exactly as cards do today. `blockpage_lead_tally`
  (`lib/view/blockpage/lead/`) makes one bounded pass over `source_count` (at most 3).
- A line (`Divider`) stands between two blocks that are both shown and both not cards. Behind a block that always stands it is a part of the page;
  while all blocks before are quiet it is data (`/b13/_rule`), so the stamp stays when one of them gets something to show. Where no line may stand
  there is neither.
- Pictures are counted over the whole page: `SCREENFRAME_PICTURES_MAX`.

## Words that are not sound

Nothing a person has written takes the page away. Every word that is handed in is cleaned: a line break and other control signs become one space, hidden
signs are left out except those of an emoji, a broken letter becomes `?`, and what is over the limit ends with `…`. A page without a title is "This page".

An entry of the menu, a note, a button or a way without words or with an address or a name that is not sound is left out, and so is everything over the
limit. One line at the end says so: "This page is too full to show everything. Left out: entries of the menu, notes." That line, "Nothing now: …" and "There is nothing on this page yet."
(or `page.empty`, the caller's own sentence) for a page without blocks stand in `_quiet`, which is always there.

## The strip of a try

`strip` (`strip/blockpage_strip.h`) says that the page is looked at in a try. It is a state of the whole page, not a block: a `Card` with `juiTone`
`warning` (`_try`), directly above the bar on a phone and at the top of a wide page, outside of what scrolls. Its first words say which side is shown,
`before` and `after` are one choice (`_go` with `turn`, so the page script changes the page in its place), `may_drop` and `may_keep` are the two deeds,
and `_try__what` opens `_try__list`: `lines`, then the reason. The list stands in the same frame: above the first
row on a phone, below the row on a wide page. The page script gives the frame two thirds of the height when it would be higher, and `lines` scroll. `says` and `ways` stand on a page
where nothing differs, `warns` above the deeds. Three layouts: one row from 600, two rows from 380, below that each group has a row of its own. `/try/open`
and `/try/all` are the page script's: on a low screen the second hides all but the first row. A `mark` of an entry of the menu is a dot at the place of
the count, and ", changed" in its spoken name. Without a strip not one byte of the page is another one.

## The stamp

The first 8 bytes of the SHA-256 over all parts, as 16 letters. **The parts depend on the page, its arrangement, the rights and the width, never on
the number of rows, a state or a note.** So a page with the same stamp is refreshed by its data alone, and nobody loses his place or what he typed.
A document that shows the rows of one source in several lists has the head before the first of them and the button for more after the last, in the
order of its parts.
The head of a list, `b12__list__head`, is always there, so "Show the next ones" / "Show 3 more" does not change it either. What does: a block that became a line, a
foot that comes or goes, a notice that a block may not be read any more, another menu or way.

| `build->how` | When | What goes out |
|---|---|---|
| `STAY` | the page on top has the same address and the same stamp | one line for `_` and one for each block; never the form, the menu or the answers |
| `OVER` | the page on top is the parent, nothing lies under it, and both fit into the renderer together | one new page; the parent stays below |
| `NEW` | everything else | one new page, then the old ones go; they go first when both do not fit together. |

With two pages open, another stamp on the upper one, or another page of the same parent (`parent` 1: the arrow to the next night), takes only the upper
one away: the page below stays when it fits beside the new one. `build->below` says how many pages stay below.

## Limits

| What | Limit |
|---|---|
| blocks, entries of the menu, notes, buttons of a note | 12, 15, 6, 2 |
| a title, a name, a way | 160 bytes |
| a line, a foot, the words of a note | 512 bytes |
| an address | 200 bytes; letters, digits and `/_.-?=&%:+,`; never `//` in front |
| the text of a page | `BLOCKPAGE_TEXT_BYTES`: 98,304 |
| rows of one list | 40; 3 at least before a block folds |
| one text | 8,192 bytes, as in the renderer |
| drawn words the renderer writes itself (numbers, days, money, templates) | 24,576 bytes |
| descriptions and labels for a reader | 5,600 bytes |
| values | 1,000 |
| settings of all parts, as the renderer keeps them | 65,536 bytes of the 81,920 of JUI |
| everything else the renderer counts | `screenframe_room_enough`, `screenframe_room_at_once` |
| drawn parts | 500 of the 512 the renderer lays out at once, **each row with all its parts**: a row of 15 parts leaves room for 30 rows. Our count is above the renderer's: a full night has 447 here and 378 there |

The bytes of the one message are what fills first: about 100 for every value and about 250 for every part, so twelve blocks with a list each come down
to a few rows, and one document of 77 parts takes more than a third of a page.

A form of rows that two lists of one block share is written once (`spare` in [`screendoc`](../screendoc/README.md)); it still counts as drawn for every list.
A press without values says no `context`: the renderer sends an empty one.

The weight of a page is the sum of its blocks. It is never read again as a whole; a test compares the sum with `screenframe_room_of` for every page
it writes.

## Head and menu

The head is one line: the title, and "As of 23:40", which reads the page again. With a way back or from day to day there are two lines: *Back* and "As
of" in the first, the title between `‹` and `›` in the second. So *Back* and the day before can never be taken for each other, and a screen
reader hears the day behind each. With `charts_told` every chart stands as text (`lib/view/screenchart`). With `small_title` the title has the size of a card's heading, for a page whose first block says the large thing itself. When
`page.earlier` or `page.later` is set, `_ways` stands behind the last block: a `Row` of borderless buttons with `arrowBack` and `arrowForward`,
the earlier one at the left and the later one at the right, also when it stands alone; a `Column` when `wide` is below 360. `blockpage_way.spoken`
is what a screen reader hears, `says` when it is empty.

`wide` is the width of the window in pixels divided by the size of its letters over 16. At 200 % text the page of a phone comes by itself.

| `wide` | Menu |
|---|---|
| under 360 | a bar with 3 entries and *More* |
| 360 to 599 | a bar with 4 entries and *More* |
| from 600 | all entries at the side and *All pages* |

The blocks stand in one column right beside the menu, of at most 840 below 1,200 (`BLOCKPAGE_PAIR_FROM`) and 720 from there on; what is left of the width stays free at its right. It changes in steps of 40, so a window that becomes a little
wider keeps its page. A finished body has the whole width.

**On a phone the list `_scroll` stands directly in `root`,** with nothing between them: whenever the menu is not at the side and no width is left free.
The renderer lets a list reach the edges of the window, with the 16 px inside it, only when nothing but a Column, Tabs or a List stands above it. A finger
at the very edge then scrolls the page and has the scroll bar. Otherwise `_middle`, a Row, holds the list and the free width `_beside`.

**Two columns** (`beside`, `aside`, `page.pair`): from `BLOCKPAGE_PAIR_FROM` (1,200) on, without a finished body, and with at least one block on the
right and one on the left, the blocks stand in `_pair`, a `Row` of `_pair__main` (the blocks with neither `beside` nor `aside`) and `_pair__side`
(those with `beside` or `aside`), each in the order of the page. A screen reader and Tab go through the whole left column, then the right one. When
every block on the right is an `aside`, the page is in thirds: the left column has `weight` 2, the right one 1, and the two take up to
`BLOCKPAGE_ROOM_THIRDS` (920). With a block that has `beside` among them it is in halves as before: the left and right columns both have `weight` 1,
`aside` blocks stand in the right column, and the two take up to `BLOCKPAGE_ROOM_PAIR` (1,040). `pair` is set by the caller before the first block,
from all blocks of the page, because a block is written before the ones behind it are known: then no block has a line. `thirds` says whether every
right block is an `aside`, as opposed to `beside`. With `pair` set and one column empty (a quiet block that has nothing to show counts as empty at the left, not at the right), the blocks stand in one column, in the order of the
page. At 200 % text a window of 1,200 is 600 wide and stands in one column, with
the right blocks below the left ones. The two lists are written by `lib/view/blockpage/columns/`.

`blockpage_room` says what a block in one column has beside the menu: 256 less with the menu at the side, from 1,200 on at most 720 (`BLOCKPAGE_ROOM_MOST`); below that, and with `page.broad`, at most 840 (`BLOCKPAGE_ROOM_BROAD`),
rounded down to 40, at least 200. In two columns `blockpage_room_column` tells a block how wide its own column is: in halves each column has half of
at most 1,040 (520); in thirds the left column has two thirds of at most 920 (600) and the right, narrow column one third (280), each rounded down
to 40. A block whose column is below `BLOCKPAGE_NARROW_BELOW` (600) is told that width, below 600, and chooses its narrow form.

One entry is always lit: the page itself; else the page its way back leads to, such as *Nights* for a single night; else *More* or *All pages*.
*More* and *All pages* lead to `/menu`. With one entry or none there is no menu. A sign that the renderer's menu does not know is left out.
- **Head and menu**: "As of 23:40" uses `"variant": "caption"` and `"juiTone": "quiet"`, keeping `"As of 23:40. Load the page again"` for screen readers.
- **The head and the notes** (`lib/view/blockpage/head/`, `lib/view/blockpage/notes/`): the parts of the line at the top of a page, and the card a note is drawn in. Their words and rows are of this package.
- **More rows** (`lib/view/blockpage/rest/`): When the page can fetch more rows (`next_answered`), `_more` draws a single borderless button with data-bound words: `"Show <N> more"` when `1 <= N <= rows`, `"Show the next <rows> of <N>"` when `N > rows` (where `rows` is the source's configured `rows`, defaulting to `40`), or `"Show the next ones"` when the remaining count is unknown. The words of the button have the tone `accent`, the sentence has none. `note` is empty, so no sentence stands beside it and a screen reader hears only the button words. When it cannot fetch more, it keeps the caption sentence (`"<N> more <one|many>. Ask an owner of the club."` or `"There are more <many>. Ask an owner of the club."`). With nothing left, `more` is empty.
- **Numbers on entries** (`lib/view/blockpage/badge/`): an entry that `counts` shows its number, `99+` above 99. Numbers of entries that the bar has no place for stand together on "More".
- **All pages** (`lib/view/blockpage/pages/`): With `page.lists_pages`, only entries not already shown in the bar or side menu are listed above the blocks, wrapped in one `Card` (`_pages`) around the `Column` (`_pages__in`, `juiRows: true`). Each row is one borderless button with a trailing `arrowForward` icon (`juiTone: "quiet"`). When an entry carries a `says` line with visible text, the button displays it as a quiet caption (`variant: "caption"`, `juiTone: "quiet"`, `juiVerbatim: true`) cleaned with `blockpage_clean` to `BLOCKPAGE_TITLE_BYTES` (160), and carries `@accessibility.label` set to `<title>, <says>` so a screen reader announces both lines as one button. An entry without a line shows its title alone with no empty line below it. When the page does not fit inside `BLOCKPAGE_*` limits, all `says` lines are dropped first (leaving titles, arrows, and the card); only if it still does not fit are blocks shortened or folded as usual. On a wide window (`>= BLOCKPAGE_NARROW_BELOW`), the side menu holds all entries (at most `BLOCKPAGE_ENTRIES`, 15) so `blockpage_lists_pages` is false and no card is drawn; `"Signed in as"` stays shown. An entry with a number (`badge`) shows it before the arrow, in the tone `warning`, and in the label. When nothing is left to list, no card is drawn and (with no blocks) `page.empty` is shown.

## What a page can send

| Name | From | Context |
|---|---|---|
| `_go.<address>` | menu, a day, *Open* | none |
| `_back.<address>` | *Back*; the address is that of the page above | none |
| `openUrl`, no event | a button that names `link:<name>`, with the address of `page.links` | the address |
| `_again` | "As of" | none |
| `_next` | "Show the next ones", only with `next_answered` | `list`, `after` |
| `_first` | "Back to the first" | `list` |
| `_note` | a button of a note | `note`, `press` |
| `_signin` | an answer that asks for it | none |

`list` is the key of the block for its first list, and `<key>_<source>` for any other, such as `b3_shifts`; the name of such a source has at most 15 bytes,
or its rest has no button. Nor has one whose last row has an id that no address takes. Behind `?after=` of an address stand `list`, a point and `after`.

What a button inside a block sends is judged by `screendoc`. At most one button of a page is filled: the first one that asks for it.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_test` | twelve blocks and thirteen, order, the stamp, a block that fails, names, titles, lines, states, denied blocks, cleaned words |
| `blockpage_count_test` | heading count row, `1`/`10`/`10+`/empty/unread, denied/self-titled/folded, two renders, refresh in place, room weight |
| `blockpage_lists_test` | more rows, a later start, pictures, notes |
| `blockpage_link_test` | links out of the club: the address of the page, a name without one, unsafe addresses, 200 bytes |
| `blockpage_send_test` | the three ways to send a page, 512 parts and 513, the page below |
| `blockpage_room_test` | twelve full lists, folding, the first block, the largest frame, computed letters, drawn parts with their rows |
| `blockpage_pages_test` | the buttons for all pages, and that a page without `lists_pages` is byte for byte as before |
| `blockpage_menu_test` | bar and side at 320, 359, 360, 390, 599, 600 and 1280, the head, one filled button |
| `blockpage_card_test` | cards: whole, quiet, a line, denied, no line beside a card, the stamp, a block that folds as a card |
| `blockpage_lead_test` | leading blocks: two sources, one/many/cut/page two, failed/partial-denied, calm, quiet empty, denied, folded, stamp, two blocks, byte equality without `leads` |
| `blockpage_pair_test` | thirds at 1,200 and not at 1,199, halves and mixed halves, an empty column, no line in two columns, 200 % text, a narrow column, the stamp |
| `blockpage_body_test` | a finished body, what it may not name, 480 parts and 1,000 values |
| `blockpage_fuzz` | parts, data and address of a body from any bytes |
