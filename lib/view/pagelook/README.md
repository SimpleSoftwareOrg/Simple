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

## The words of a source

`pagelook_words` belongs to the source's name in the document, not to its read, so one read can be asked twice with different words. **A source without `many`
is a sentence made from its first rows**, such as the next shift: it asks only for the rows the document wants and never says that there are more. Use it only
when the page leads to the rest in another way. Every other source asks for 40 rows, shows as many as the document wants, and says how many more there are.

- Words from a read lose marks nobody sees; line ends and other control bytes become a space. A text of more than 1,020 bytes ends in "…".
- Text that is not UTF-8, or an identity that would change, becomes "(not readable)".
- Rows that do not fit into 65,536 bytes of JSON are left out from the end, and the page says that there are more.

## The lines

The first line is for the script in the browser: `{"at":"/","title":"Friday 26 December","how":"new","surface":"page"}`. The lines of `screenframe` follow.
Every page is drawn anew. `ask->held` says that the browser still shows a page of ours; then its surface is taken away first.

When everything is read and empty, the page says so and adds `page->advice`, the caller's own sentence, if there is one.

**A page of words** has no document (`document` is empty): the title line, the caller's notes and links. For "There is no such page for you." and the like.

## Not done here

- `hide` and `only` of a document: such a document is refused, so nobody believes that something was hidden.
- Several blocks, one read for two sources, a page that keeps its place when it is read again.
- No text is compared with the letters of the renderer's fonts. A sign that the fonts do not have is drawn as the renderer draws it.

## Memory

Two lists of 40 rows with names of 64 bytes, all of them long, need less than 900,000 bytes of the arena; `pagelook_test` prints the number. A
document near the limits of `screendoc` beside eight full lists does not fit; then the look is `PAGELOOK_BROKEN`.

## Tests

| File | What |
|---|---|
| `pagelook_test` | the page, one source a turn, failed, denied, empty and shortened sources, the memory |
| `pagelook_life_test` | begin, drop, nothing stays behind, a page of words, links, cleaned words |
| `pagelook_fuzz` | any bytes as the answer of a read |
