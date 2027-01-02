# `screendoc`: may this document be a screen?

A pure module. It reads one A2UI v1.0 document (a surface with its components and our extension `simple_screen`) and says whether it may
be drawn as a screen. What stands in the words themselves is seen by `lib/view/screentext`. It knows no system: the reads with their
columns, the presses and the closed reads come in as `screendoc_rules`.

- `screendoc_check(doc, input, reasons)` gives true, or false with one to eight sentences in `reasons`, one a line. Each names the place and
  says what to write instead. Words of the document come back in them only as printable ASCII.
- `screendoc_rules_sound(rules)` is for the test of the caller's tables.
- `input->arena` needs `SCREENDOC_ARENA_BYTES`; `doc` points into it. `reasons` needs `SCREENDOC_REASONS_BYTES`.
- `input->scraps`, when it is there, takes the room for counting functions, so that only what `doc` points to stays in `input->arena`.
- `screendoc_again(doc, checked, arena)` makes a document of a look from a checked one that stays as it is: the same parts, an own walk, own room for counting.

## What is refused

Everything not named by the table of parts, at every level. Beside that: a setting such as a variant, an icon or a weight bound to data; a
picture that is not a picture column; a path of the top inside a row (it would be drawn once for each row); a press whose values are not the
columns of the same names, or are not identities or switches; a part with no place or two; written addresses, telephone numbers and marks
nobody sees; more than two empty lines in a row or 12 lines in one text; more than the limits in `screendoc.h`.

A Text and an Icon may have a colour by its meaning, `juiTone`, and a Text may be `juiStrong`, and may have a size, `juiSize` (`title` or `figure`): all stand written in the screen. A
`juiTone` may be chosen by `juiChoose` or `juiPick` when every result is a written tone, or
an empty text for no tone.

## Functions and facts

A setting that shows words takes text, a path, or a function: `{"@call": "juiSum", "args": {...}}`, nested, and `${formatNumber(value: guests)}` inside the
text of `formatString`. `compute/src/screendoc_functions.c` is the table: what each function takes and gives. What is not in it is refused. A column with a
`fact` (`lib/view/rows`) is a raw value, and its kind decides where it may go:

- **What is shown is written.** A bare number, cents, a day, a state or a yes and no is refused with the name of the function that writes it. A column
  without a `fact` is finished words of the server: it is shown as it is and cannot be calculated with.
- **Like goes with like.** Money is added to money, a day is compared with a day, never two words. An amount of money is never written in a screen, only
  numbers for units and limits. A word compared with a state, or named in `from` of `juiPick`, is one of its `states`; without `otherwise` all of them are there.
- **Not known stays not known.** `juiKnown` gives words, never a number; `unknown` of `juiChoose` too. `not` stands only around `required`, because it
  would turn a comparison that is not known into a yes.
- **Lists.** `juiSum`, `juiCount`, `juiSmallest` and `juiLargest` take a list of the row or, from anywhere, of a source: `/costs/rows`. Between `${` and `}` a path from the
  top stands alone; a function over one is written as JSON, because the page renames such paths.
- `/page/today` (a day) and `/page/now` (a day with a time) are there everywhere, also in rows.
- **A sum with its state.** A fact may name others that go with it (`rows_field.with`). A screen that uses the fact, also inside a sum over a list, and not
  those of the same source is refused: `uses "bar_cents" but not the fact that says whether it is whole`. So no screen can show a sum that is not complete
  without having the fact that says so at hand; what it writes about it, the checker does not judge.
- `juiShown` of a Column takes a yes or no. A setting that wants a day (the catalogue of JUI says "ISO 8601") takes a day of the data as it is.
- **Charts** (package `chart`). A BarChart with 1 to 5 Series, or a PieChart, stands in the part drawn for a row of a source and takes one list of that row.
  `label` names a point: a day, words, or `juiPick` over a state. `value` is a number or money of the list, or `juiDivide` by a written whole number with at
  most 3 decimals; all Series of a chart are of one kind. The title (`@accessibility`) and the words for a number that is not known are written in the screen.
  When a column of the same list says whether the value is whole (`with` of its table: `known`, `whole`, `final` or a name that ends so), the Series or the
  pie names it in `known`; "no" is a point that is not known. A chart looks at one such fact: a value with two of them in its list, or with one
  that says yes when it is not whole (`estimated`), is refused. `known` speaks for the chart alone: a text with the same value needs the fact itself.
  At most 6 charts, 31 points, 8 parts of a pie; and in one document 372 values (31 for the points of a BarChart and 62 for each Series, 24 for a pie) and
  5,200 bytes to tell them, with the longest number, the words for "not known", the name of a point (cut at 24 bytes) and every row that a page always shows
  (3, or `rows` of the source), so that a block with charts fits a page by itself on every day. What is drawn of it: `lib/view/screenchart`.
- One setting holds at most 128 values, paths and functions.

- **Marks nobody sees** are those of `json_utf8_hidden`, and signs without a shape of their own: U+2800, private letters, rings around
  letters. U+200D passes only between two emoji, U+FE0F only where an emoji has it (`json_utf8_in_emoji`).
- **Names of parts and sources** are small letters, digits and `_`, a letter first, without `__` and without `_` at the end (`screendoc_name_sound`).
  `screenframe` joins its ids from them with `__`. So an id falls apart at its first `__` in one way only, and no two parts of a page can share one.
- **Words from the data stand sign for sign.** A Text whose `text` is not written in the document needs `"juiVerbatim": true`, written so. Without it
  the renderer reads Markdown: "# Friday" becomes a heading without its sign. No document can set it to anything else. `screendoc_text_stands`
  answers this for one part; `screenframe` asks the same function for every part of a finished page. A renderer that does not know the
  property drops it without a word, so the caller also asks `screenframe_draws_verbatim`.
- **Addresses and telephone numbers** are looked for after folding: letters, digits, dots and dashes of other alphabets become the plain
  ones they look like. `evil.com`, `клуб.бг` and `name@evil.de` are addresses. A date (`31/12/2026`, `2026-12-31`) never counts as digits of
  a telephone number. The lists are not complete and cannot be: `evil dot com` passes.
- **A button** holds a Text with something to read or an Icon, and no other button. `screendoc_press.word` names what the action does, such
  as "Approve". A button of this action needs a Text that says only this word, or shows the column `says` of the button's own row, where the
  server writes it. The author's own words can stand beside it. An action whose switch turns its meaning round has `answer`: a button that sends
  `flag` as true needs the words `when_true`, one that sends false needs `when_false`, and one that takes the switch from elsewhere needs `word`.
- **A button in rows** needs rows that keep their press: they, and every row around them, have a column `id` (`rows_table_ids`). The lists `none` and
  `may` need none: `none` has only the column `text` and `may` has no columns, so a button there can take nothing from a row. It can only open a
  screen by its written name, which is the same for every row. A `TextField` or a `DataGrid` is not in the table of parts; whoever adds one extends `screendoc_buttons`
  first: a field needs the same `id`, a grid a `rowKey` bound to it.
- **What a press sends** is identities and switches of its own row, never the number of a row. An action with a `word` changes something for good, so
  `screendoc_press.shown` names the taken column with the state, such as a hash of the content, and the server refuses when the thing has another
  state by then. `screendoc_rules_sound` is false without it, and for an action that names a screen with it. **That alone does not prove what the
  person saw:** the value is read when the finger lifts. It does so only together with an `id` that changes with the state (see `rows`).
- **A `_press` button waits from the press on.** A `Button` whose event is `_press` needs `"juiBusyOnPress": true`, written literally in the
  screen, and no other part or button may carry it. It is checked alongside `juiVerbatim` rather than in the generated `kinds/src/screendoc_kinds.c`.

**A button out of use.** `"@checks": [{"condition": {"@path": "waits"}, "message": "..."}]` on a `Button`: one check, its condition is a switch
column of the row, its message is written. The button keeps its place and its height while it cannot be pressed. This is only what a person sees:
the server refuses the press by itself.

**What a reader does not hear.** `"@accessibility": {"hidden": true}` is taken only on a `Text` with fixed words, such as the dot between two
values. A value is never hidden from a screen reader, and `hidden` stands alone.

Written words can still say something wrong, and the `label` for screen readers can differ from the text. That is acceptable only because
the server asks on a page of its own before anything happens. An application must not start an action from a screen without that page.
The lists above lean on it too: endings such as `evil.top` or `evil.fr` are not in them and pass. **Whoever wants to remove the question page or
let an action skip it must first replace this check:** without the page a sentence on a screen is all a person has to go by.

## Values and moves of the page

An argument of a read has a kind (`screendoc_argument.kind`). A document writes its value, or `{"param":"night"}` for a value of the address.

| Kind | Written in the document |
|---|---|
| `NUMBER` 0 | a whole number from `least` to `most` |
| `NIGHT` 1, `MONTH` 3 | `"2026-12-31"`, `"2026-12"`, a day or month that exists |
| `RANGE` 2 | `"week"`, `"month"`, `"last_month"` |
| `CHOICE` 4 | one of 1 to 16 `choices` of the row |
| `PICK` 5 | an id of `least` to `most` (at most 64) letters, digits and `.` `_` `-` |
| `WORDS` 6 | `least` to `most` (at most 64) bytes of text with something to read and no marks nobody sees |
| `PLACE` 7 | nothing: it comes only from the address |

`screendoc_rules.parameters` lists the values the address of this page has, at most 8, each with its kind. A name that is not there, or a value of
another kind, is refused with the name. The value itself never stands in the document: the caller takes it from the address it has read.

With `screendoc_rules.moves` a button may also start one of five moves: `_go` with `{"to":{"@path":"open"}}`, where the column is a link of the
row (`ROWS_COLUMN_LINK`), or with `{"to":"link:staff"}`, a name of `screendoc_rules.links` (at most 8, 24 bytes each) for a page outside, and `_back`, `_again`, `_next`, `_first` without a context. No action of the caller may have one of these names.
`_press` takes `tap`, `thing` and `seen` from the row and may carry `named` or `kind`, what the browser may call the page of the press; which button may have which, `tools/screenblocks.sh` decides.
A column that is a link is never shown as text.
Without parameters and without `moves` a document is judged as before.

"Close to it" names only what differs in one letter of four, or holds the word that was written. It looks through all reads and presses of
the rules, so the caller passes only those this person may use.

## Which columns a document shows

After `screendoc_check` each source knows what the document uses under its rows. Every reference goes through one place (`screendoc_column_named`):
a path, a `${...}`, a picture, a label for readers, a value of a press, a list inside a row. So whatever is accepted there is marked there.

| Function | Says |
|---|---|
| `screendoc_shows_column`, `screendoc_shows_list` | the column or list with this place in the table of the read is used under this source |

Two sources of one read are marked apart; `screendoc_part.source` says to which source a part in rows belongs. A table has at most 256 columns and 64 lists; `screendoc_rules_sound` is false above that, and past
the last mark nothing counts as shown.

## Forms a person fills

An action with `screendoc_press.fields` takes named fields. Its button sends an event with the name of the action, and the context gives its fields: each a value
written here, a column of the row, or `{"@path": "/form/<name>"}`, the field of an input of the same screen.

- All of the first `take_count` fields must be there, of the others any; a name the action does not have is refused, and so is an unknown action.
- `/form/<name>` needs an input that fills it. Inputs are `TextField`, `MoneyInput`, `Select`, `CheckBox` and `DateTimeInput`; they stand outside lists. A field of
  money (`screendoc_press.money`) is filled only by a `MoneyInput`, which gives whole cents. `screendoc_press.days` marks fields of kind day (never also in `money`), so
  `pageblocks` can tell which always-filled row column fits a day field when the table cannot send open ids.
- Put each input in a `FormItem`. It has a label, and its `error` is the text at `/form/faults/<name>` of the input inside, never of another one: there the
  server's words appear.
- The button says exactly the word of the action.
- `screendoc_check` alone (and `pageblocks` when the row already sends an open `id`) accepts any non-list, non-picture, non-link column of the row in a form button's context; `pageblocks` restricts it to always-filled day columns (`screendoc_press.days`) or always-filled non-sign-in identity columns (`screendoc_press.ids`) only when the table cannot send open ids.
- Inside an outer row or a one-level nested list whose shape has an `id` column, `TextField` (non-number for `ROWS_FIELD_WORDS`, `variant: "number"` for `ROWS_FIELD_NUMBER`), `MoneyInput` (`ROWS_FIELD_MONEY`), `Select` (`ROWS_FIELD_CHOICE`, requiring at least one `SelectOption` child with values in `states`), and `CheckBox` (`ROWS_FIELD_YES`) may bind by relative path to a non-sign-in column marked as a field; `DateTimeInput`, `/form/...`, duplicate inputs on one column, shapes with more than 12 field columns, sign-in field columns, and sign-in columns in row button contexts are refused even without a list button or with an open `id`. A button whose action sends one or more `screendoc_press.lists` fields is refused when the sum of all its lists plus its other context and the 256-byte envelope exceeds 16,384 bytes (`SCREENDOC_PAYLOAD_MAX`), estimating `ROWS_FIELD_WORDS` as `6 * field_bytes + 2` and non-`whole` display-only word columns as 0. An unreferenced row input's source or list is checked against the same 16,384-byte limit.
- An action that is done at once takes no fields from a document at all, see the next section.
- `form` is therefore no name of a source.

## What is done at once

Most actions are asked first on a page of the server. An action with `screendoc_press.at_once` is not, so the button is all a person sees. A document
decides nothing about it but where it stands:

- **Its values come from its row.** The action cannot be started by its own name. Its button is a `_press` with `tap`, `thing` and `seen` in a row of
  `screendoc_at_once.read`, the one read whose rows are the thing it acts on. The server fills these three only for a person who may press.
- **It stands beside the thing.** The same source shows the column `words` of the list `list` in a `Text`, such as the lines of an article. What
  holds that `Text` and not the button has no `juiShown`, except `required` of the list itself: then the thing is never hidden while the button stays.
- **Its words come from the action.** The button holds one `Text`, and it says only `word`, or by the state of the row `done_word`:
  `juiChoose` with `juiEqual` of the column `state` and the state `done`. No other text, no icon and no `@accessibility` stand in or on it.

`screendoc_rules_sound` is false when the read has no such columns, or when two actions name the same read. What a document cannot be judged on: the
sentence beside the button.

## Forms that are the same

A part has one place: it is judged with the rows it stands in, so two lists never name one form in the document. When all is judged, `screendoc_forms` compares
the forms the rows of the lists are drawn with, part by part with everything below. A form that is the same as an earlier one is `spare`, and so is
everything in it; `screendoc_part.form` of its first part says which one can be drawn in its place. Only the ids and the order of the settings may differ. A
button is never the same as another one, and two forms are only the same when they stand in the same button, or in none.

## Four counts

They take the checked document and a `screendoc_feed`: the data as the page will get it, `{"source":{"rows":[],"none":[],"may":[]}}`, and how
many rows of each source are used. So the caller can shorten a list until the page fits, without parsing again.
A count looks at each drawn part at most four times, however wide its Row is (`walk.looked`; `screendoc_count_test`).

| Function | Counts | Limit |
|---|---|---|
| `screendoc_drawn` | parts the renderer draws, rows times parts | `SCREENDOC_DRAWN_MAX` |
| `screendoc_stored` | bytes in the renderer's store of words: a word twice, on a button three times | `SCREENDOC_STORED_MAX` |
| `screendoc_computed` | drawn words the renderer must write itself: a number, a day, money, a template of more than one piece | `SCREENDOC_COMPUTED_MAX` |
| `screendoc_spoken` | descriptions and labels for a reader | `SCREENDOC_SPOKEN_MAX` |
| `screendoc_found` | the rows of one read that a person really finds, one bit a row | |

**The weight of the parts** (`lib/view/screenweight`): a screen may keep 35,840 bytes of settings (`SCREENDOC_KEPT_MAX`) and send 57,344; the rest of the renderer's room
belongs to the page around it. A shorter list does not help here, so a screen over it is refused when it is stored, not when it is opened.
One setting has at most 768 steps and one part weighs at most 16,384 bytes. JSON in one part goes at most 16 levels deep, the part itself counted, whichever
setting it stands in; the page reads with the same constant (`SCREENWEIGHT_DEPTH_MAX`, `blockpage_deep_test`). A deeper part is refused by its name. A page has
10,240 more for its head, a menu of 15 entries, its notes and the frame of the block (`SCREENFRAME_AROUND_KEPT`); very long addresses in all of them take more.

**A row of too many parts** (`src/screendoc_crowd.c`): a page cuts a list to 3 rows (`SCREENDOC_ROWS_LEAST`), or to `rows` of its source when that is less, and
then folds the block. So a screen that draws more than 240 parts (`SCREENDOC_CROWD_MAX`) with these rows is refused, and the largest row is named. Only what
stands whatever the data counts: nothing below a `juiShown`, no list inside a row. 240 leaves room for a full menu.

**One `primary` button**: a page fills one button only. A second one in the same screen is refused.

**Words of a function** (`compute/src/screendoc_sized.c`) are counted from above with the values of the row: the longest branch of a choice, never
all of them, a number with its signs, a day with the longest name. A word that a function only hands through (`juiKnown`, `juiChoose`, `juiPick`, a
template that is one path) is a text of the data or of the document: the renderer points to it, and it costs nothing in `screendoc_computed`. What
lies outside the view costs the renderer nothing either, but the server does not know the view: a very large window full of computed words can
still end in "…".

**A part that is not shown** (`compute/src/screendoc_stands.c`): a Column whose `juiShown` is false for its row counts one drawn part, and nothing
below it counts. Only a path, `juiEqual` with a written value, `required`, and `and`, `or`, `not` of those are decided. Everything else, and a value
of the page, counts as shown. A value that is missing or null hides.

**One name is kept for the page:** no source may be called `answers` (`screendoc_answers`). The page writes its own answers there.

A read names its telling column in `says`: a column of any kind. A read whose columns are all facts may leave it out (NULL); then none of its rows
is ever found.

A row is found when its telling column (`says`) stands there as plain Text, word for word and with no other label for screen readers, in an
open place and not too far down.

- **Open place:** on the way from `root` to the Text stand only Columns, at most two Cards, and at most one Row. This Row has its ids
  written, and beside the way it holds nothing, or one Icon without a weight. Everything else can squeeze the row, push it aside or cover it.
- **Not too far down:** at most 24 lines below the top or below the row found before it. A picture counts as 8 lines, a part without words
  as one, 40 letters as a line. In a Row the line is shorter: each part has its share by weight.

A wrong "not found" costs one more line of the page around the screen. A wrong "found" hides an alert. So in doubt it is not found.

With `feed == NULL` the counts take no data: no rows, and each `may` list drawn once.

## The table of parts

`kinds/src/screendoc_kinds.c` is written by `tools/screenparts` from the schemas at the renderer's pin. Do not edit it.

## Tests

| File | What |
|---|---|
| `screendoc_documents_test` | four whole screens pass, wrong ones are refused with the exact sentence |
| `screendoc_refusals_test` | values, settings, paths, places, written words |
| `screendoc_count_test` | drawn, stored and found |
| `screendoc_crowd_test` | 240 parts drawn and one more, fewer rows, parts that may be hidden, a second filled button |
| `screendoc_hidden_test` | ways to hide an alert: weight, width, cards, icons, long text; no setting for a colour, no part that covers |
| `screendoc_verbatim_test` | each Text of four screens without `juiVerbatim`, or with another value |
| `screendoc_shown_test` | which columns and lists count as shown, two sources of one read, the most columns of a table |
| `screendoc_limits_test` | each limit at its edge, the arena, unsound rules |
| `screendoc_address_test` | each kind of argument, values of the address, the five moves, unsound rows |
| `screendoc_weight_test` | the two weights of a document at their edge, and which words count as computed |
| `screendoc_compute_test` | functions, what does not belong together, calculations with an end |
| `screendoc_with_test` | a fact without the facts that go with it, also through a sum and through another source |
| `screendoc_sized_test` | the counted length of a function against the words the renderer draws; parts that are not shown |
| `screendoc_fuzz` | edits of the four screens, or raw bytes; a document that passes also goes through the counts |
| `screendoc_address_fuzz` | raw bytes as arguments of a read and as the action of a button |
