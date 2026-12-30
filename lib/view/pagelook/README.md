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

`ask` as the caller gave it (`number` is the person, `now_utc` the time, `base_offset_s` the clock a day, a moment and a time of a fact are written in), and the `source`: the read, its arguments as the document has them, and how
many `rows` are wanted at most. The answer is what `rows_collect` writes, in `answer->place`, with its length in `answer->bytes`. A read that leaves rows out
says so with `rows_rest`.

| Answer | The page says |
|---|---|
| `PAGELOOK_READ` with rows | the rows |
| `PAGELOOK_READ` without rows | the `calm` sentence of the source |
| `PAGELOOK_READ` without rows, but some were left out | could not be read just now |
| `PAGELOOK_FAILED`, or an answer that is not whole | could not be read just now |
| `PAGELOOK_DENIED` | no access to the `area`, and who can give it; with the page's `closed` those words and the `area` alone |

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
- `only` with `only_count`, when it is given, is a closed list: whatever the document shows and `also` names, no other column leaves. It takes the same names, and
  a name that is no column opens nothing. For a login that may see less than the page shows; without `only` the two rules above are all.
- **A button in rows needs `id`**, in its own row and in each row around it, or a press could reach the row beside it. The document cannot name it, so
  `also` must; without it the look is `PAGELOOK_BROKEN`, before anything is read.
- Each table of words has a test of its own: a column that is not shown holds a marked value, and the mark is nowhere in what is sent.

## The words of a source

`pagelook_words` belongs to the source's name in the document, not to its read, so one read can be asked twice with different words. **A source without `many`
is a sentence made from its first row**, such as the next shift: it asks only for one row and never says that there are more. Use it only
when the page leads to the rest in another way. Its document has `"rows":1`; any other number, or none, is `PAGELOOK_BROKEN`. Every other source asks
for 40 rows, shows as many as the document wants, and says how many more there are.

- Words from a read lose marks nobody sees; line ends and other control bytes become a space. A text of more than 1,020 bytes ends in "…".
- `pagelook_clean` (`pagelook_clean.h`) is this cleaner; `pageblocks` uses it too.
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
- Several blocks, one read for two sources, a page that keeps its place when it is read again: that is [`pageblocks`](../pageblocks/README.md).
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
| `pagelook_same_test` | the page that is live is the same bytes |
| `pagelook_fuzz` | any bytes as the answer of a read, and edits of a whole answer; a hidden column never appears |
