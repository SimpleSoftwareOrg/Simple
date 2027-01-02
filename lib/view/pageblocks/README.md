# `pageblocks`: several blocks on one page

A pure module: the same idea as [`pagelook`](../pagelook/README.md) with the same callbacks, for a page of up to 12 blocks that `blockpage` draws. It knows
no club: the caller gives the table of blocks, the one table of rights, the addresses and the reads. `pagelook` stays as it is and is what is live.

## Use

1. `pageblocks_bind(bound, part, documents, arena)` for each block. The caller binds in its `plan`. With `binding.kept` the document,
   its tree and `bound->doc`, the checked document, stay in that room as long as it lives; then a look copies the checked document and does not read it again
   ([shelf](../screenfile/shelf/README.md)). Without it nothing bound is held between two looks. False: the block is not sound; the caller takes its next choice (the built-in
   document), and a page that has the block all the same shows a line in its place. Binding is the package `bound`; `pageblocks.h` brings it along.
2. `pageblocks_open`, `pageblocks_begin`, `pageblocks_step` until it no longer says `PAGEBLOCKS_MORE`, `pageblocks_drop` when nobody waits, as
   with `pagelook`. `lines` is as there too: begun anew for each look, and wiped by the caller. `PAGEBLOCKS_WAITS` is `PAGEBLOCKS_MORE` with nothing to do now: every
   source that is left has said `PAGEBLOCKS_LATER`. Serve somebody else and come back in some milliseconds.

| Step | Does |
|---|---|
| plan | reads the address, calls `plan`, decides **every** right. For an address that no row has, `plan` may give a row of its own in `plan->address` (a page that is only tried); without one there is no page |
| one for each source that is open | asks `read` once, or takes the answer the last read gave to the same question; keeps the rows as JSON |
| one for each block | writes the block into the page |
| close | sends, or says from which block on it must be written shorter; then those blocks are written again |

A step reads at most one answer of 99,328 bytes (`PAGEBLOCKS_ANSWER_BYTES`, which also holds the drawn page before line 1 is added; `lines` holds `PAGEBLOCKS_LINES_BYTES`, 114,688 bytes) and keeps at most 40 rows, 1,000 values and 16,384 bytes of it. All sources together keep 98,304 bytes, in
equal places given out before the first read, so a long list never takes the room of another one.

## Between two steps

Other people's work goes on between two steps, so nothing of the caller's is looked at twice.

- **The look owns its texts.** Everything `plan` hands in, the address and what the browser holds are copied, cleaned and cut in the step that gets them: at
  most 24 entries of the menu and 12 notes, 98,304 bytes for the longest plan there can be. Their memory may be changed or freed right after. Only
  tables of the program stay where they are: `rules`, the bound blocks, the letters.
- **Every step begins with `now`**: a number that changes with the store (`store`), a clock that only goes on (`now_ms`), the time for rights with an end
  (`now_s`), and the list of rights of the person as it stands (`lib/view/pageblocks/moment/`). When the store or the rights are not what they were, or a right has ended, all that was
  read is wiped and the page begins anew in the same step, with new rights. So nobody gets data read or written after the moment a right is taken.
- A page begins anew twice at most. After that:
  - **The store changes again, the rights do not**: the look goes on. What was read stays, the rest is read as it is now, and the page goes out under its
    "As of". So a busy evening never keeps a page away.
  - **A right changes**: the look ends with "This page changed while it was being made. Load it again.", written in that one step.
- **What the look causes itself is no change.** Events written within the calls `opened` and `read`, such as the note that somebody looked, may move
  `store`; the look takes the new number over. A right that changes in the same call is still seen. A note must be written within the call: one that comes
  later looks like the change of somebody else.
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

## An answer that comes late

`read` may say `PAGEBLOCKS_LATER` and work on. The look may have begun anew, given up after 1,000 ms or been dropped by then, and **nobody is told**. So
the application files an answer by its question and the rights it was made for: `look->read`, `arguments`, `only`, `after`, `rows`, `classes_left_out`
and the person. Never by the place of a block or by the order of the calls: after beginning anew another block can stand there, or another right can hold.
`read` with the same question and rights takes the filed answer; one that nobody asked for again is thrown away by the application, at the latest when
the look ends or its place is given to another one.

## Rights

They are decided in the first step, and again whenever the page begins anew, from `rules->needs` (the table of all rights) and `rules->classes` (one need for each class of columns). There is
no other list.

- A source whose read, or one of whose arguments, the person may not use is **never read**. An argument without a row in the table of rights counts as one. The block says its title, the area and who can give access.
- A joined block is denied as a whole when one of its reads, or one class of any of its columns, is closed.
- A column of a closed class is not in the data. Only when rows are shown, the block says which class is left out. What the rows would have held
  changes nothing.
  Therefore `read` gets `classes_left_out` and hands it on to `rows_collect` with its table: a closed column takes nothing of the 99,328 bytes. An answer
  that holds one all the same is not whole.
- A value out of a closed column is not handed on to another read: that source is denied too.
- A folded block shows its line only when none of its sources is denied. One of them denied: its title and *Open*. All denied: its title and who can give
  access. A block that is not sound could decide no right, so its line is not shown either.
- **Looks that are recorded** (`FACE_STORED`) are read only after `opened` said yes; it is called once, before the read. Without `opened` they are not
  read. For every
  other look nothing is called. What `opened` writes down is not decided here. `FACE_NEVER` cannot be bound.
- **The viewer** (`MAY_CALLER_VIEWER`, see `lib/view/may`) comes without a person; with one, or anybody else without one, no page begins. It reads only `FACE_QUIET`
  looks that `needs->viewer` names, so `opened` is never called for it, also when a look that leaves a note is named by mistake. A class of columns is closed for it
  until its bit is in `rules->viewer_classes`, and a class that needs an area stays closed. Its sentences say "Not for this login: ..." and name no owner.

## A document that depends on the width

A document may have parts for a narrow window (`narrow` of a block file). The caller chooses the form when it binds, from the width of the column the
block stands in: `blockpage_room_column` gives it, one column has at most 720 from 1,200 on and 840 below, halves have 520 each, thirds 600 and 280.
A look has one room of `PAGEBLOCKS_ROOM_BYTES` (196,608) for all that is bound for it; `pageblocks_room` hands it to `plan`. A block that does not fit in it any
more is a line in its place.

## Links to other pages

A column of the kind link holds `<thing>:<id>` and names in the table the one thing it leads to. A button takes it: `_go` with `to`.

- A button in rows that only leads (`_go`) sends nothing, so a table whose rows cannot all send their `id` takes it too. A button whose action takes named fields
  and is asked first (`screendoc_press.fields` without `at_once`, never `_press`) is also taken there when every row column in its context (beside `/form/<name>`
  fields and written values) is of its own row, has rank `ROWS_RANK_ALWAYS`, is not `ROWS_CLASS_SIGNIN`, and matches the field's kind (`ROWS_COLUMN_DAY` for `screendoc_press.days`, `ROWS_COLUMN_IDENTITY` for `screendoc_press.ids`);
  it leaves `pressed` false and the server still checks rights, fields and the question as before. Any other button there needs the `id` of its row and of each row around it.
- Sources with inputs inside rows or referenced by a `screendoc_press.lists` button must send an open `id` column (`pressed = true`), have at most 12 field columns and no `ROWS_CLASS_SIGNIN` field column on that shape, and stay within the 16,384-byte browser payload limit including `also` columns (summed across all lists and other context of each button, and checked per row input even without a button). Row buttons never pass a `ROWS_CLASS_SIGNIN` column even when the row has an open `id`.
- A button whose context sends both a `/form/<name>` value and a value shown by the page (any other `@path`, relative or absolute) binds only when the source it
  reads from (every source of a joined block, or each source named by an absolute path) is asked with a non-setting `night`, `month` or `thing` parameter of the address.
- `leads(context, ask, page)` says whether this person may open that page. It is asked **once for each page a block links to**, never for a row, in the
  look's own steps; when the page begins anew it is asked again. Without `leads` nothing is a link.
- Open: the cell becomes the address of the page row with that `thing`, whose pattern has exactly one value.
- A page that takes no value has the thing `page_` and its name, and the cell is `page_knowhow:all`.
- Closed, or no page has that thing, or the class of the column is closed: the button is its words alone, the column is not in the data, and nothing
  stands beside it.
- One cell that names another thing, or an id the address does not take, is the mark "(not readable)", and the browser does not follow it. So a view
  writes the cell in every row.

## Sources

- `from`: an argument takes the value of a column of the **first kept row** of an earlier source of the block; a day becomes `2025-12-26`. No row or no
  value: the later source is empty and is not asked. Longer than 64 bytes: could not be read.
- `{"param":"night"}`: the value of that name. An empty value leaves an argument out that need not be there. A name the plan does not have, or a value the
  argument cannot take (a day that is none, a number outside its limits, a choice that is not among its choices), fails the source, and the block says so.
- **Settings of a block** (`part.settings`, from its words half): `{"param":"days"}` is looked up in `values` of **this block**, then in those of the page.
  A value the setting does not take (`screenblock_setting_takes`), or none, is the setting's `first`. So a copy of a block has values of its own, and no
  value from outside reaches a read unchecked. Values without a setting of that name are not looked at. A block binds only if everything its setting takes
  is taken by the argument too. A choice of whole numbers with a counting word (7, 14 or 31 days) fills a number.
- `given` of a joined block: `{argument, parameter}` or `{argument, fixed}`, because its document cannot name the arguments of its reads. The same values, the same rights.
- `only`: the one row whose `id` is `plan->thing`. Not found, but rows were left out: could not be read.
- `join`: the answers are kept as they came, cut at whole rows, and joined after the last one. One missing: the rows of the others and "Some of this could
  not be read just now." No rows then: could not be read, never "nothing".
- `extra` of a joined block: a source the page can do without. Whoever may not read it gets the block without it and without a word about it, it is not
  asked, and the join finds `read` false. Without `extra` one denied source denies the block. One that fails is said as above. Never the first source.

## Links out of the club

A button names an entry of the server's own table, never an address: `"action":{"event":{"name":"_go","context":{"to":"link:staff"}}}`. The names a
document may use are `links` of the document rules. The plan hands over `page.links`, `{name, address}`, those this person gets. The page then carries the
address in a call of `openUrl`, which the renderer opens in a new tab without telling where it came from. No entry, or an address that is not plain
`https://`: the button and its words are not on the page, and the block stands.

## The first line

`{"at","title","how","surface","stamp","live","late","weight","drop","next"}`. `live` is `ask.live` as a decimal number in a string: how far the caller had seen the log before
the look began, for a page that listens for changes. It is in every kind of answer, and left out when `ask.live` is 0 and for an address without a page or one this
person may not have. `late` is `ask.late`, and left out with `live`: the caller names changes of this page with a delay. A page without the word counts as late. The title is cleaned like the one on the page: 160 bytes, no hidden signs. When the plan has words in `over`, they stand in `ended` behind them: the try behind this address is over. `how` is `new`, `over` or `stay`. The browser gives `surface.stamp.weight` of each page back in
`holds` (`lib/view/pageblocks/holds/`), at most two, the lower one first. `weight` has **four** numbers: components, values, bytes, and the bytes of the settings. With three, the
page counts as full in
the fourth. What is not whole counts as nothing held.
`next` holds the addresses that the plan names in `next` (at most four, `PAGEBLOCKS_NEXT`): pages that a reader may ask for ahead. It is left out when the plan names none; who may open them is the plan's matter.

`?after=<key>.<id>` goes on with the first list of that block, `?after=<key>_<source>.<id>` with another one, such as `b3_shifts`. The source is the name
in the document; a later list has at most 15 bytes, or the block does not bind. One list goes on at a time: the others start at their first row. A name
that is no list of the page changes nothing. A joined list goes on in what its reads gave, so it ends, without the button, where one of them was cut.

A page that is not there and one the person may not have say the same: "There is no such page for you." Unless the plan has a way back of its own, it
leads to `/`, by the title of that row.

Days, times and sums are written by `face_words` with `rules->base_offset_s` and the `now_utc` of the ask.

- **Whole-text columns (`whole = 1`).** `rows_whole_words` keeps `\n`, turns `\r\n` and lone `\r` into one `\n` (not counted as a change), turns `\t` into one space, drops other control bytes and hidden signs (except emoji joiners/selectors), tries `drawnsigns_compose_sign` for display only when `letters` is set (without setting `words_changed`; unchanged when `letters` is `NULL`), and passes the result through `screenframe_plain`. Output with notices is at most `PAGEBLOCKS_WHOLE_BYTES` (8,192, tied to `SCREENFRAME_ROOM_TEXT`). If any tab, other control sign, hidden sign, or un-drawable letter was changed or dropped, `\n(This text holds signs that this page cannot show.)` is appended once and `slot->words_changed` is set. A text that is not UTF-8 shows "(not readable)" and sets it too. If the text still does not fit, it is cut at a UTF-8 boundary, `\n(The text goes on. This page cannot show all of it.)` is appended after the signs sentence when both apply, and `slot->words_cut` is set. Both flags live in `pageblocks_slot`, are cleared when the slot is read anew, and `signs_lost` keeps its meaning. A page that later asks a person for a yes must read both. Normalization, display composition (`pageblocks_whole_compose`), and UTF-8 fitting are single linear passes over the input length (at most 65,535 bytes) and `PAGEBLOCKS_WHOLE_BYTES` (8,192 bytes); `json_utf8_in_emoji` looks at most two characters back and one ahead, `screenframe_plain` scans at most 8,192 bytes with fixed-bound emoji/font lookups (`SCREENFRAME_SPANS_MAX`).
- **Browser-drawn signs (`rules->drawn`).** `NULL` (every page today) leaves every byte unchanged. When set to a `drawnsigns_bundle`, `whole` columns walk the original input once with `drawnsigns_walk_begin`/`drawnsigns_walk_next` (`lib/view/drawnsigns`): browser-drawn signs stay verbatim, consume one place from the page-wide `drawn_used` counter (at most `drawn->places`, reset per page, on `blocks_anew`, and on an unreadable text), and do not set `words_changed`. Without usable `letters`, every visible sign is `DRAWNSIGNS_NOT_SHOWN`. A sign not in the font or Emoji 14.0 table that is a 2-code-point letter plus combining mark is tried through `drawnsigns_compose_sign` (canonical precomposed forms in `U+00C0..U+017F` and `U+0400..U+045F`) only for display, without touching stored text, hashes, or `words_changed`; marks without a composed form stay named as not shown. Once places run out, further browser-drawn signs count as not shown (`U+XXXX, no room left`). Boxes and exhausted emoji set `signs_lost` on the page. Missing signs, keycaps, hidden/control signs, and exhausted emoji are named by `\n(This page cannot show ...)` (at most 5, then `; and N more`, bounded by `DRAWNSIGNS_SENTENCE_MAX` = 270 bytes) and set `words_changed`. When `drawn` is set and the body must be cut, `pageblocks_whole_fit_drawn` walks the body with `drawnsigns_walk_next` up to the room so a cut never leaves half a sign and `words_cut` stays set; without `drawn`, `pageblocks_whole_fit` cuts between UTF-8 code points. `pageblocks_whole_drawn_loop` is one linear pass advancing by at least 1 byte per sign; `pageblocks_whole_fit` and `pageblocks_whole_fit_drawn` scan at most `PAGEBLOCKS_WHOLE_BYTES`.

## Limits

| What | Most |
|---|---|
| blocks, sources of a block, open sources | 12, 4, 12 |
| document of a block | 32,768 bytes, 160 parts |
| all that is bound for one look | 196,608 bytes |
| arguments of a source, their fixed text | 8, 511 bytes |
| settings of a block, with those of the page | 8 |
| links out | 8, 200 bytes each |
| value of the page, value handed on | 64 bytes |
| whole-text column (`PAGEBLOCKS_WHOLE_BYTES`) | 8,192 shown bytes |

`PAGEBLOCKS_TEXT_BYTES` (16,384 encoded JSON bytes per source) and `PAGEBLOCKS_KEPT_BYTES / open` (8,192 at 12 sources) bound the JSON-encoded kept rows; a row that does not fit is reported by `cut` or a failed block. `PAGEBLOCKS_MASKED_BYTES` (4,096) similarly fails a spaced/masked cell longer than 4,096 bytes.

Not served yet: `hide`. `pageblocks_block.counts` passes through to `blockpage_block.counts`, so the block's heading shows the count from its own first source read without a second read. `pageblocks_block.leads` copies and cleans its two strings into the look's buffer and passes them to `blockpage_block.leads`.

Twelve blocks of long lists need less than 400,000 bytes of the arena.

| Test | What |
|---|---|
| `pageblocks_test` | steps, one question asked once, failed, empty and folded blocks, signs without a letter |
| `pageblocks_extra_test` | a source left out in silence for whoever may not read it |
| `pageblocks_rights_test` | denied reads, arguments, columns, joined blocks; the same bytes whatever is behind them |
| `pageblocks_read_test` | `from`, `only`, `join`, recorded looks, slow answers, ids of buttons |
| `pageblocks_send_test` | the first line, `holds`, `after`, unknown addresses, a page made shorter |
| `pageblocks_room_test` | binding at each look, the day of the page, an address that is only tried |
| `pageblocks_late_test` | a store that never rests, what the look writes itself, late answers filed by question and rights |
| `pageblocks_link_test` | links to open and closed pages, cells that lead nowhere, the way to the first page |
| `pageblocks_list_test` | the next rows of a first, a second and a joined list |
| `pageblocks_setting_test` | values of a block and of the page, `given` of a joined block, links out |
| `pageblocks_bind_test` | what a block must have |
| `pageblocks_bind_form_test` | asked form buttons in rows with always-filled matching columns, and refused cases |
| `pageblocks_bind_place_test` | form buttons sent with page values require a non-setting address parameter on the source (including nested, joined and top buttons) |
| `pageblocks_change_test` | texts freed, rights taken or ended, a person gone, a row gone, between any two steps; two times anew; the longest plan |
| `pageblocks_life_test` | nothing stays after a drop at any step, memory, 1,000 values, 12 open sources |
| `pageblocks_viewer_test` | the viewer: only quiet looks and opened classes, no note, no name, also with late answers and when the page begins anew at any step |
| `pageblocks_whole_test` | `whole` columns: line breaks, `\r\n`/`\r`/`\t`/controls/hidden signs/boxes, exact sizes, UTF-8 borders, ordering, flags, non-`whole` unchanged |
| `pageblocks_drawn_test` | `whole` columns with `drawn`: emoji sequences, range edges, 100 places across texts/blocks, 101st, next page, `blocks_anew`, double `pageblocks_begin`, numbering, 5/6 misses, sizes |
| `pageblocks_drawn_cut_test` | `whole` columns with `drawn`: whole-sign cuts on family/flag/skin-tone, `signs_lost` for box/no-room/ordinary, 150 emoji without letters |
| `pageblocks_drawn_refund_test` | `whole` columns with `drawn`: dropped row and unreadable text return places; decomposed letters composed for display (with and without `drawn`, unchanged without `letters`), stress mark and two combining marks named |
| `pageblocks_whole_edge_test` | `PAGEBLOCKS_TEXT_BYTES` and 12-source `PAGEBLOCKS_KEPT_BYTES` limits report failure or `cut` |
| `pageblocks_write_test` | second try in `pageblocks_write_block` falls back to a line when the document fills the arena |
| `pageblocks_fuzz` | any bytes as an answer, in `holds`, as an address, and in a `whole` column |
