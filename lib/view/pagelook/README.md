# `pagelook`: one look at a page, a step at a time

A pure module: no clock, no files, no connection, no rights. The caller gives one document that `screendoc` accepts, says for each of its
sources what to call it, and answers one question: read this source. `pagelook` turns the answers into data and lets `screenframe` draw the page.

## Use

1. `pagelook_open(look, bytes, capacity)` once at the start, with `PAGELOOK_ARENA_BYTES` of static memory aligned to `CORE_ARENA_MAX_ALIGN`.
2. `pagelook_begin(look, page, ask, asks)` for each look. False: something is missing, nothing has begun. A look that was still under way is
   dropped. The texts and tables behind `page`, `ask` and `asks` must stay as they are until the look is over.
3. `pagelook_step(look, lines)` once a turn, with the same `lines` of `PAGELOOK_LINES_BYTES`, until it no longer says `PAGELOOK_MORE`.
   `PAGELOOK_DONE`: `lines` holds the page. `PAGELOOK_BROKEN`: `lines` is empty; the caller answers that the page cannot be made.
4. `pagelook_drop(look)` when nobody waits any more. It does nothing after the end of a look.

| Step | Does |
|---|---|
| first | checks the document and that every source has its words |
| one for each source | asks `read`, turns the rows into JSON |
| last | writes the page |

So a look of two sources has four steps and never reads two sources in one turn. After the end, and after `pagelook_drop`, all memory of the look is
zero: names of people do not stay behind.

## What `read` gets and gives

`ask` as the caller gave it (`number` is the person, `now_utc` the time), and the `source`: the read, its arguments as the document has them, and how
many `rows` are wanted at most. The answer is what `rows_collect` writes, in `answer->place`, with its length in `answer->bytes`. A read that leaves rows out
says so with `rows_rest`.

| Answer | The page says |
|---|---|
| `PAGELOOK_READ` with rows | the rows |
| `PAGELOOK_READ` without rows | the `calm` sentence of the source |
| `PAGELOOK_READ` without rows, but some were left out | could not be read just now |
| `PAGELOOK_FAILED`, or an answer that is not whole | could not be read just now |
| `PAGELOOK_DENIED` | no access to the `area`, and who can give it |

One source never takes the rest of the page with it.

## Only the columns that are shown

A page is easily read with the browser's own tools, and whoever may see a list may still not see every column of it. So the data of a source holds only

- the columns and the lists inside its rows that the document uses under **this** source (`screendoc_shows_column`, `screendoc_shows_list`), and
- the columns named in `also` of its words, for a link or a button of a row.

Everything else of the answer is dropped without a word: it is in no line and in no note, whatever the read says. Two sources of one read do not lend
each other columns.

```c
static const char *const nights_also[] = {"id", "helpers/id"};
{.source = "nights", .name = "The coming nights", .area = "the calendar", .calm = "No nights are planned yet.",
 .one = "night", .many = "nights", .also = nights_also, .also_count = 2},
```

- A plain name is a column of the source's rows; `list/column` is a column of a list inside them. It leaves only when the document shows that list.
- A name that is no column of the read is a mistake in the table: `PAGELOOK_BROKEN`, before anything is read.
- **A button in rows needs `id`**, in its own row and in each row around it, or a press could reach the row beside it. The document cannot name it, so
  `also` must; without it the look is `PAGELOOK_BROKEN`, before anything is read.
- Each table of words has a test of its own: a column that is not shown holds a marked value, and the mark is nowhere in what is sent.

## The words of a source

`pagelook_words` belongs to the source's name in the document, not to its read, so one read can be asked twice with different words. **A source without `many`
is a sentence made from its first row**, such as the next shift: it asks only for one row and never says that there are more. Use it only
when the page leads to the rest in another way. Its document has `"rows":1`; any other number, or none, is `PAGELOOK_BROKEN`. Every other source asks
for 40 rows, shows as many as the document wants, and says how many more there are.

- Words from a read lose marks nobody sees; line ends and other control bytes become a space. A text of more than 1,020 bytes ends in "…".
- Text that is not UTF-8, or an identity that would change, becomes "(not readable)".
- Rows that do not fit into 65,536 bytes of JSON, or that hold more than 1,000 values together, are left out from the end, and the page says that
  there are more. Both are counted after the columns are dropped. When not even the first row fits, the source could not be read.
- One row that is not whole, such as text where a yes or no belongs, makes its whole source "could not be read".

## The lines

The first line is for the script in the browser: `{"at":"/","title":"Friday 26 December","how":"new","surface":"page"}`. The lines of `screenframe` follow.

`lines` belongs to the caller. **Begin it anew (`core_buf_init`) for each look:** when a page did not fit, the buffer keeps its overflow mark, and every
later page in it is `PAGELOOK_BROKEN`. **And wipe it when the page is sent:** `pagelook` clears its own memory only. After `PAGELOOK_BROKEN` the buffer is
empty, but the bytes behind its end may still be those of a page that was half written. A route or a title that is not whole UTF-8 is
`PAGELOOK_BROKEN` too; there is never a page without its first line.

Every page is drawn anew. `ask->held` says that the browser still shows a page of ours; then its surface is taken away first.

## A list that goes on

With `page->next_answered` a shortened list whose rows send `id` as text has the button "Show the next ones"; without it, or without `id`, the page
says "2 more nights. Ask Claude for the whole list." The press is `_next` with the name of the source and the `id` of the last row on the page. Set it
only where the script and the caller answer that press: a button nobody answers is never on a page that a person sees.

The caller gives both back in the next `ask`: `after_source` and `after`. Only that source finds `after` in its question. The read leaves out the rows
up to that one and says how many in `answer->before`; the page then says "You see 11 to 12 of 12." with the button `_first`, "Back to the first". When
the row is not there any more, or nothing stands behind it, the read starts at the first row and sets `answer->gone`; the page says so. For a source
that was not asked so, both count for nothing. A name that is no list of the page, or one of the two without the other, is `PAGELOOK_BROKEN` before
anything is read.

When everything is read and empty, the page says so and adds `page->advice`, the caller's own sentence, if there is one.

**A page of words** has no document (`document` is empty): the title line, the caller's notes and links. For "There is no such page for you." and the like.

## Not done here

- `hide` and `only` of a document: such a document is refused, so nobody believes that something was hidden.
- Several blocks, one read for two sources, a page that keeps its place when it is read again: that is `pageblocks`, below.
- A column is shown or not for everybody. Rights to single columns are for the read: it leaves the value out of its answer.
- No text is compared with the letters of the renderer's fonts. A sign that the fonts do not have is drawn as the renderer draws it.

## Memory

Two lists of 40 rows with names of 64 bytes, all of them long, need less than 900,000 bytes of the arena; `pagelook_test` prints the number. A
document near the limits of `screendoc` beside eight full lists does not fit; then the look is `PAGELOOK_BROKEN`.

## Tests

| File | What |
|---|---|
| `pagelook_test` | the page, one source a turn, failed, denied, empty and shortened sources, the memory |
| `pagelook_columns_test` | only what is shown leaves, two sources of one read, `also`, ids of buttons, 1,000 values, a page that breaks while written |
| `pagelook_life_test` | begin, drop, nothing stays behind, a page of words, links, cleaned words |
| `pagelook_fuzz` | any bytes as the answer of a read, and edits of a whole answer; a hidden column never appears |

# `pageblocks`: several blocks on one page

`pageblocks.h`, target `:blocks`. The same idea with the same callbacks, for a page of up to 12 blocks that `blockpage` draws. It knows no club: the
caller gives the table of blocks, the one table of rights, the addresses and the reads. `pagelook` above stays as it is and is what is live.

## Use

1. `pageblocks_bind(bound, part, documents, arena)` once for each block when the program starts. False: the block is not sound; it is a fault of the
   program, and a page that has it all the same shows a line in its place.
2. `pageblocks_open`, `pageblocks_begin`, `pageblocks_step` until it no longer says `PAGEBLOCKS_MORE`, `pageblocks_drop` when nobody waits, as above.
   `lines` is as above too: begun anew for each look, and wiped by the caller. `PAGEBLOCKS_WAITS` is `PAGEBLOCKS_MORE` with nothing to do now: every
   source that is left has said `PAGEBLOCKS_LATER`. Serve somebody else and come back in some milliseconds.

| Step | Does |
|---|---|
| plan | reads the address, calls `plan`, decides **every** right |
| one for each source that is open | asks `read` once, or takes the answer the last read gave to the same question; keeps the rows as JSON |
| one for each block | writes the block into the page |
| close | sends, or says from which block on it must be written shorter; then those blocks are written again |

A step reads at most one answer of 65,536 bytes and keeps at most 40 rows, 1,000 values and 16,384 bytes of it. All sources together keep 98,304 bytes, in
equal places given out before the first read, so a long list never takes the room of another one.

## Between two steps

Other people's work goes on between two steps, so nothing of the caller's is looked at twice.

- **The look owns its texts.** Everything `plan` hands in, the address and what the browser holds are copied, cleaned and cut in the step that gets them: at
  most 24 entries of the menu and 12 notes, 98,304 bytes for the longest plan there can be. Their memory may be changed or freed right after. Only
  tables of the program stay where they are: `rules`, the bound blocks, the letters.
- **Every step begins with `now`**: a number that changes with the store (`store`), a clock that only goes on (`now_ms`), the time for rights with an end
  (`now_s`), and the list of rights of the person as it stands. When the store or the rights are not what they were, or a right has ended, all that was
  read is wiped and the page begins anew in the same step, with new rights. So nobody gets data read or written after the moment a right is taken.
- After beginning anew twice, the third change ends the look: "This page changed while it was being made. Load it again.", written in that one step.
- Between two steps the arena is empty. So several looks can share one: each needs its own `pageblocks`, and only one step runs at a time.
- `now` says no when the person is not there any more: `PAGEBLOCKS_BROKEN`, and nothing is written.
- `opened` is asked once for the same question, also when the page begins anew, and an event it writes itself is no change of the store.

## What stays inside its block

| What happens | The page says |
|---|---|
| `read` fails, or its answer is not whole | could not be read just now, in this source |
| `read` says `PAGEBLOCKS_LATER` | the others come first; then it is asked again. After 1,000 ms by `now_ms`: could not be read just now |
| `late` says yes: the time of the whole page is over | everything not read yet could not be read just now; the page goes out |
| the block is not sound, or its key or title is not | a line in its place |
| a 13th open source | could not be read just now |
| rows with buttons that have no `id` of their own | could not be read just now: a press could reach another row |

## Rights

They are decided in the first step, and again whenever the page begins anew, from `rules->needs` (the table of all rights) and `rules->classes` (one need for each class of columns). There is
no other list.

- A source whose read, or one of whose arguments, the person may not use is **never read**. An argument without a row in the table of rights counts as one. The block says its title, the area and who can give access.
- A joined block is denied as a whole when one of its reads, or one class of any of its columns, is closed.
- A column of a closed class is not in the data. Only when rows are shown, the block says which class is left out. What the rows would have held
  changes nothing.
  Therefore `read` gets `classes_left_out` and hands it on to `rows_collect` with its table: a closed column takes nothing of the 65,536 bytes. An answer
  that holds one all the same is not whole.
- A value out of a closed column is not handed on to another read: that source is denied too.
- A folded block shows its line only when none of its sources is denied. One of them denied: its title and *Open*. All denied: its title and who can give
  access. A block that is not sound could decide no right, so its line is not shown either.
- **Looks that are recorded** (`FACE_STORED`) are read only after `opened` said yes; it is called once, before the read. Without `opened` they are not
  read. For every
  other look nothing is called. What `opened` writes down is not decided here. `FACE_NEVER` cannot be bound.

## Sources

- `from`: an argument takes the value of a column of the **first kept row** of an earlier source of the block; a day becomes `2025-12-26`. No row or no
  value: the later source is empty and is not asked. Longer than 64 bytes: could not be read.
- `{"param":"night"}`: the value of that name from the plan. An empty value leaves an argument out that need not be there; a name the plan does not have
  fails the source.
- `only`: the one row whose `id` is `plan->thing`. Not found, but rows were left out: could not be read.
- `join`: the answers are kept as they came, cut at whole rows, and joined after the last one. One missing: the rows of the others and "Some of this could
  not be read just now." No rows then: could not be read, never "nothing".

## The first line

`{"at","title","how","surface","stamp","weight","drop"}`. The title is cleaned like the one on the page: 160 bytes, no hidden signs. `how` is `new`, `over` or `stay`. The browser gives `surface.stamp.weight` of each page back in
`holds`, at most two, the lower one first. `weight` has **four** numbers: components, values, bytes, and the bytes of the settings. With three, the
page counts as full in
the fourth. What is not whole counts as nothing held.

`?after=<key>.<id>` goes on with the first list of that block. A second list of a block, and a joined one, name their rest without a button.

A page that is not there and one the person may not have say the same: "There is no such page for you."

Days, times and sums are written by `face_words` with `rules->base_offset_s` and the `now_utc` of the ask.

## Limits

| What | Most |
|---|---|
| blocks, sources of a block, open sources | 12, 3, 12 |
| document of a block | 4,096 bytes, 60 parts |
| arguments of a source, their fixed text | 8, 511 bytes |
| value of the page, value handed on | 64 bytes |

Not served yet: columns that are links (`pageblocks_bind` refuses them), arguments of the document for a joined block, `hide`.

Twelve blocks of long lists need less than 400,000 bytes of the arena.

| Test | What |
|---|---|
| `pagelook_same_test` | the page that is live is the same bytes |
| `pageblocks_test` | steps, one question asked once, failed, empty and folded blocks, signs without a letter |
| `pageblocks_rights_test` | denied reads, arguments, columns, joined blocks; the same bytes whatever is behind them |
| `pageblocks_read_test` | `from`, `only`, `join`, recorded looks, slow answers, ids of buttons |
| `pageblocks_send_test` | the first line, `holds`, `after`, unknown addresses, a page made shorter |
| `pageblocks_bind_test` | what a block must have |
| `pageblocks_change_test` | texts freed, rights taken or ended, a person gone, a row gone, between any two steps; two times anew; the longest plan |
| `pageblocks_life_test` | nothing stays after a drop at any step, memory, 1,000 values, 12 open sources |
| `pageblocks_fuzz` | any bytes as an answer, in `holds` and as an address |
