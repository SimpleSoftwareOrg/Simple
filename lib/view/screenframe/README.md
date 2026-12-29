# `screenframe`: what the server puts around a screen

A pure module: no clock, no random numbers, no files, no rights. It has two parts: **the page around a screen** (`screenframe_page_write`), and the
answer to one question: **can this page surely show this text?** If not, nobody can say *Yes* there.

## Use

1. `screenframe_signs_read(signs, file, arena)` reads the list of signs that belongs to the renderer's bundle, once at the start. It is whole, or
   it is empty and the answer is false.
2. `screenframe_letters` names the list, the family and the weight in which a text is drawn. `of_this_page` is true only when the page that
   asks draws with the bundle this list came with. After a deploy an open page still draws with the old one.
   `as_they_stand` is true only when that page draws words sign for sign: `# Friday` with its `#`, `*` and `_` too. A renderer that reads
   Markdown out of a text shows another text than the one that goes out. Without both, everything is `CANNOT`.
3. `screenframe_judge(letters, text)` judges the **whole original text**, never a line or a part of it.
4. `screenframe_text_part(text, room, part)` gives one part of a long text, broken into lines. False means: no *Yes*. It judges the text itself.

5. `screenframe_draws_verbatim(capabilities, arena)` says whether a renderer knows `juiVerbatim`, from the capabilities line of its bundle. Its
   answer belongs into `as_they_stand`. A line that is missing, cut or too long is a no.
6. `screenframe_bundle_read(bundle, sums)` makes the name of the served bundle from its `SHA256SUMS`: the SHA-256 of the four hashes of `jui.wasm`,
   `protocol.wasm`, `fonts/fonts.json` and `catalogs/site.json`, a line each. The page makes the same name from the bytes it runs, never from an address.
   `screenframe_bundle_is(bundle, told)` gives `of_this_page`. It replaces no other check: the hash of the shown text is compared as well.
   What it leaves out is listed below.
7. `screenframe_room_of(room, lines, arena)` counts a finished page the way the renderer does, `screenframe_room_enough(room)` holds it against
   our limits. Both must be true before the page goes out.

## The page around a screen

`screenframe_page_write(lines, page, arena)` writes the three lines of a page: the surface, the data, the components. False means: send nothing, the
old page stays. The caller has done the reads and knows the person; the document is one `screendoc` has accepted.

- **No two ids can be equal**, by their form. Ids of the frame begin with `_`, ids of the document with a letter; its `root` is drawn as `_page`.
  A joined id has `__` between its parts, which no name of a document, a source or a note may hold: `waiting_list__more`, `_state__alerts`,
  `_note__late__text`. Tabs are numbered (`_go__0`). Only small letters, digits and `_` are used, because the renderer refuses other ids.
- The part that scrolls holds, in this order: the title line, the notes, the screen, the links, who is signed in, and at its very end the list
  `/answers`. The bar with
  the other screens stands below it and is left out when there is only one. There is no button to sign out.
- **A list never ends silently.** When not all rows fit, the longest list gets shorter, alerts last. Below it stands "12 more posts wait." with
  "Show the next ones", which carries the id of the last shown row and never a count. **The button is drawn only with `next_answered`.** The caller sets
  it in the same change that answers the press `_next`; without it the line says "Ask Claude for the whole list." A later page says "You see 24 to 40 of 40.".
  A list whose rows have no id cannot be continued: "Ask Claude for the whole list."
  At most 40 rows of one source are taken; 41 count as not read. Rows of more than 262,144 bytes together are shortened before anything else.
- **What was not read is never shown as calm.** Read and empty, not read, not allowed, and cut are four states with four sentences.
- When everything is read and empty, the page says "There is nothing more here for you now." and behind it the caller's own `advice`, if there is one.
  It does not say so while an alert is open.
- Without any right, a person reads one sentence for each closed area, also when the document asks for its rights itself.
- Alerts that the screen does not show itself stand on top as a note, so no document can hide them. Alerts that are "none" with a count above 0, or in an
  unknown state, count as not read; then the page never says that there is nothing more.
- **The caller's own notes** (`notes`, at most 4) stand below the alerts and above the screen. The module knows no words of an application: name, words, and
  if wanted a warning and one button with its action come from the caller. A name is like a name in a screen, at most 32 letters, and each only once.
  A note without words, or with only one of button and action, makes the whole page false. So do two notes with one name: a page with a key twice is
  refused when it is counted.
- **The title line** has the `title` on the left and "As of 23:40" (`read_at`) on the right. The time is itself the button that reads again
  (`_again`); a screen reader hears "As of 23:40. Load the page again". Without a title there is no line, and a time without a title makes the page false.
- **Links** (`links`, at most 4) are buttons with an edge below the screen that open an address outside. A document cannot hold one, so they come from the
  caller: words and an address of at most 200 bytes that `http_url_opens` accepts: `https://` in small letters and then the
  host itself. A name before the host shows one place and opens another. Anything else makes the page false.
- Everything a caller hands in is written as one JSON value: the surface to drop, screen, title and icon of a tab, words and actions.
- `owners` may be empty: then the sentence for a closed area says "Ask an owner of the club." With `closed` the sentence is those words and the area, and no owner is named:
  for a login that is no person.
- **Names inside our sentences lose hidden signs**, such as one that turns the reading direction. Those of an emoji stay. Everything else a caller hands in
  is written as it is.
- **One broken UTF-8 letter makes the whole page false**, in the person, a tab, a note or the surface to drop as well. So a caller cuts a
  text only between letters.
- One sentence of the frame has at most 4,095 bytes, else the page is false.
- **When not even one row of each list fits, nothing is written and the answer is false.** The person keeps the page they have, or sees the caller's own
  words when there is none. So the caller must have such words ready.
- At most 380 components are drawn after the lists are filled and 24,576 bytes of words the renderer writes itself and 5,600 of descriptions; pictures cost 1 or 2 of 12.
  Then the room below is checked.

## What the name of the bundle covers

The fonts carry their content in their names, which `fonts.json` lists. The packages' wasm files run in the memory of `jui.wasm`; `site.json` holds
the SHA-256 of each, and the renderer loads no other. So everything that turns a text into letters is covered. Not covered:

- `quad.wgsl` and `quad.glsl` put finished pictures of letters on the screen. They get places and no text.
- The JavaScript files make the name, so they cannot vouch for themselves. An old one could tell a wrong name. That is why the hash of the shown
  text is compared at the press in any case.

## The room of a page

The renderer takes at most 512 components, 2,047 values and 32,768 bytes and draws a part of what is too large. So the page is counted here
first: at most 480 components, 1,000 values and 24,576 bytes. Each value counts one, objects and lists too. Each key and text counts 8 bytes
and its length, rounded up to 4. One text has at most 8,192 bytes and one key 255, as in the renderer.

The components have a weight of their own (`lib/view/screenweight`): the renderer takes 147,456 bytes in one
message, of which we take 110,592. For the settings we take 46,080 bytes of its 61,440. These numbers are provisional and wait for the JUI of branch `screens/compute`. The JUI we
measured kept 32,768. Our count is never below the renderer's. Measured with JUI 43def93c1, the first page of each kind that was not shown whole:

| Kind of component | Components | We count |
|---|---|---|
| Text with 90 written letters | 236 | 33,560 kept |
| Text with a path, a variant and a weight | 178 | 36,530 kept |
| Text with a date and a path | 82 | 47,018 kept |
| Button with four words in its action | 146 | 43,154 kept |
| Card with all of it | 250 | 42,134 kept |

The limit of one message was seen once: a page of 480 components was refused at the 358th, where we count about 145,000 sent.
These numbers belong to one version of the renderer. They are measured again with each new one.

Each line is one message and holds only what is counted here: `createSurface` the surface, the catalog, and if wanted the components and the whole data,
`deleteSurface` the surface, `updateDataModel` the whole value, `updateComponents` the components. Anything else in them is refused, because
nothing would count it.

**One message** becomes at most 147,456 bytes of records in the renderer. A surface that brings its page puts components and data into one, so they are
added up: `message`, at most 126,976, asked with `screenframe_room_at_once`. The page of one document sends two messages, so it does not ask. Data costs 56 bytes, its path and its text for each value; counted against JUI aedb2173ca53 it is exact.

Refused as well: a page whose data comes not once (a text and its hash come together), data for a path only, a last line without its
end, an unknown message, and a Text with words from the data without `juiVerbatim` (`screendoc_text_stands`).
One exception: a part of the frame whose name begins with `_` and ends with `_title` may be a heading from the data.

## Three ways to send a page

`screenframe_message_write(lines, message)` writes the parts and the data of a page, in one of three forms. Nothing here is kept for a person.

| `how` | When | Lines |
|---|---|---|
| `SCREENFRAME_NEW` | another page, or other parts | `createSurface` with parts and data, then `deleteSurface` for each; with `drop_first` the other way round |
| `SCREENFRAME_OVER` | a page on top of the one it was opened from | the same; the page below is not named |
| `SCREENFRAME_STAY` | the same page with the same parts | `updateDataModel` for each member of the data. Place, focus and typed words stay |

- A refresh never writes `/form`, where a person types, and never writes without a path. Two members with one name, or one with another sign than small
  letters, digits and `_`, make it false. So does a surface that is dropped and shown at once. At most 16 members and 2 dropped surfaces.
- `screenframe_surface_next(name, held, count)` gives the name for a new surface: `p1` to `p999999`, one more than the highest that the page holds, then
  the lowest that it does not hold. A held name that is not ours is refused.
- `screenframe_room_refresh(room, lines, arena)` counts a refresh. Values and bytes are those of the whole page.
- `screenframe_room_beside(room, held)` says whether the page fits **beside** what the browser still holds: 512 components, 2,047 values, 32,768 bytes of
  data and 61,440 of settings for all surfaces together. If not, the old one goes first.

## Each sign, the first answer counts

| Question | Answer |
|---|---|
| broken UTF-8? | `CANNOT` |
| part of an emoji: a joiner or a look where an emoji has it, a keycap, the flag of England, Scotland or Wales? | `CANNOT` |
| hidden (`json_utf8_hidden`)? | `HIDDEN` |
| no list for this page, family and weight? | `CANNOT` |
| U+000A, U+0020, U+00A0? | `SHOWN` |
| another control sign? A tab and the line ends of Windows too: a channel may treat them in another way than the page | `CANNOT` |
| on the renderer's list of signs that draw nothing? | `HIDDEN` |
| on its list of signs drawn as a space? | `SHOWN` |
| outside Latin, Greek, Cyrillic, punctuation, arrows, shapes? Marks that sit on another sign and right-to-left letters are outside | `CANNOT` |
| a width above 0 in the list? | `SHOWN` |
| anything else | `CANNOT` |

For a text `HIDDEN` wins over `CANNOT`: hidden signs are what a person must hear about. `CANNOT` is 0, so a forgotten answer shows nothing.

## Quiet pages: `screenframe_plain(letters, text, out)`

A page that only shows things does not refuse a text because of one sign. The words go to `out`, and a run of signs the fonts do not have becomes one box
(U+25A1, or `?` where the fonts have no box). True means that something was replaced: the page then says so. A sign the list names passes, an emoji too, with
the joiner or the look that belongs to it. Signs that draw nothing are left out and are not told. Without a list for the family and weight the text stands
as it is. **A page that asks a question never uses it:** there a sign that cannot be shown means no *Yes*.

## Lines

- The page tells how many letters wide its line is (`line`, 6 to 80). Lines are broken at 90 % of it: after a space, otherwise inside the word.
- The width of a sign in the list holds its kerning (the most it can add) and the rounding of the renderer, for letters of 8 pixels and more. So
  the sum is never less than what is drawn. The 10 % are for the page's layout, which the server does not know.
- A **piece has at most 21 lines.** The renderer draws at most 64 lines of one text and leaves out the rest without a sign. Were the told width
  wrong and each line broken into three, the piece would still be whole.
- **An empty line begins a piece and never ends one.** The renderer draws no empty line at the end of a text, so a person would see less room than goes
  out. A piece ends before an empty line once it has 12 lines, so the gap between two pieces falls where the text has one.
- A part has at most 2,000 bytes and 64 pieces, a text at most 8,192 bytes and 99 parts.
- A piece can be one line long and begin with any sign, also where the break is ours. Nothing is escaped.
- What is written is compared with the text, letter by letter. Only our own line ends come on top. **Known limit:** nobody can see on the page
  which line ends are ours and which are in the text. The page has to say that long lines are broken to fit.
- A list with a sign wider than 4 letters is refused, so that every sign with its kerning fits into the shortest line.

## The list

The shape is version 1 of `signs-<hash>.json` in the renderer's bundle (JUI, `docs/web-driver.md`). Only `src/screenframe_signs.c` knows it.
The file is taken whole or not at all: ranges in order, every `maxKerning` for a sign of the ranges, all lists there.

- `drawnAsNothing` and `drawnOnlyAtBreaks` are the second lock: such a sign is `HIDDEN`, unless it is a line end or a space. A tab, like every
  control sign, is `CANNOT`: one version of the renderer draws it as nothing, a newer one as a space.
- `drawnAsSpace`: other kinds of space look like a space, so they are `SHOWN`, unless `json_utf8_hidden` or the second lock has them.

`tests/signs.json` is made up. `tests/signs-b935cb0617ff.json` is the renderer's own, from JUI 618515377, unchanged.

## Tests

| File | What |
|---|---|
| `screenframe_head_test` | the title line and its button, links and their limits |
| `screenframe_signs_test` | good list, cut short, another version, wrong faces, ranges, kerning and blanks, too many signs |
| `screenframe_judge_test` | every row of the table above |
| `screenframe_plain_test` | unknown signs in a run, hidden ones, a listed emoji, the box, no list |
| `screenframe_lines_test` | breaks, pieces, parts, widths not told, a room too small |
| `screenframe_real_test` | the renderer's own list: its hash, its counts, ordinary posts, and that all it draws as nothing is hidden for us |
| `screenframe_able_test` | the capabilities lines of two real bundles, one with `juiVerbatim` and one without; wrong places, cut and too long ones |
| `screenframe_bundle_test` | the name, one file changed, a cut name, lists that are not whole |
| `screenframe_room_test` | the count, each limit at its edge, pages that are not whole, messages that are not counted, pages at the renderer's own edge |
| `screenframe_same_test` | the page of one document, byte for byte as before the page of blocks: every length of list, state, start and note |
| `screenframe_message_test` | the three forms count like the old one; order, names, members and what is refused |
| `screenframe_page_test` | forty long posts, page by page; words that try to break out; no count in a button; the weight of parts; too much for one row each |
| `screenframe_ids_test` | names that look alike, every id once and of the letters the renderer takes, a list that is the whole screen |
| `screenframe_notes_test` | notes of the caller: words, order, limits, names; hostile text in a note, a tab and the surface stays one value |
| `screenframe_edge_test` | each limit of a page at its edge and one over: rows, bytes, drawn parts, computed words, a sentence; hidden and broken letters |
| `screenframe_state_test` | read, empty, failed, denied and cut; alerts; pictures; the order of the parts |
| `screenframe_fuzz` | any text: the parts together give the text again, or it is refused; any file: a whole list or none |
