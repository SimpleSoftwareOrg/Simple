# rows: the reply of a view, as rows, and the text a client receives

`rows` is both ends of a tool's reply (`plan/wave5/host.md` section 4.6, decisions D26 and D29, rulings G6, J15,
K8). A view (a pure module of the subsystem that answers a tool) writes its reply as **rows**: a compact, typed form
of the text, carried as the tail of one `call.reply` event (`lib/mod/call/catalog`, entry `call.reply`, at most
65,488 tail bytes). Front's `mcpserve.reply` **renders** the rows into the text the client receives. The rendered
text is byte for byte the text today's tool module writes into its `core_buf_t`.

The module is pure: no writable static data, no I/O, no allocation, no other module but `lib/base/core`, the
JSON writer `lib/fmt/jw` and the `call` catalog's types. Every length is checked in 64 bits before a byte is read or written.

## The wire form of rows (a stored format)

A tail is a sequence of items. Every number is little-endian and unaligned. A non-empty tail starts with a row.

| Item | Tag | Bytes | Layout | Renders as |
|---|---|---|---|---|
| row | `ROWS_TAG_ROW` 1 | 3 | tag, `shape` u16 | nothing |
| literal | `ROWS_TAG_LITERAL` 2 | 3 + len | tag, `len` u16, the bytes | the bytes as they are |
| text | `ROWS_TAG_TEXT` 3 | 4 + len | tag, `key` u8, `len` u16, the bytes | the bytes as they are |
| unsigned | `ROWS_TAG_UNSIGNED` 4 | 10 | tag, `key` u8, value u64 | decimal, no sign, no leading zero: `0`, `18446744073709551615` |
| signed | `ROWS_TAG_SIGNED` 5 | 10 | tag, `key` u8, value i64 (two's complement) | `-` when negative, then the magnitude in decimal: `-9223372036854775808` |
| cents | `ROWS_TAG_CENTS` 6 | 10 | tag, `key` u8, cents i64 (two's complement) | `-?D+.DD`: `-` when negative, the units, `.`, two digits: `0.05`, `-123.45`, `-92233720368547758.08` |
| spaced text | `ROWS_TAG_SPACED` 7 | 4 + len | tag, `key` u8, `len` u16, the bytes as given | each byte below 0x20 as a space, every other byte as it is (today's `resvtool_put_value` loop) |
| masked text | `ROWS_TAG_MASKED` 8 | 5 + len | tag, `key` u8, `rule` u8, `len` u16, the bytes as given | the bytes as given, except those the rule masks (below); a rule other than 1 or 2 is `ROWS_MALFORMED` |

`shape` names the kind of a row and `key` the meaning of a cell, both chosen by the view; the text renderer ignores
them, and the JSON of a screen is built from them (D29, "Rows as data" below) without changing a stored event. A literal is layout (spaces,
labels, line ends) and has no key. A cell written before any `rows_begin` opens a row of shape 0 first, so every
cell the builder writes is inside a row. A text or literal holds at most 65,535 bytes.

The cents form is the one every tool module writes today (`ledgertool_put_cents`, `banktool_put_amount`,
`closetool_put_amount`, `invtool_put_cents`, ...). A sign the view wants on a positive amount (`+12.50`) or a
currency after it (` EUR`) is a literal the view writes.

Example: `Removed.\nperson 2: Old Example; removed\n` in two rows is 71 bytes
(`tests/rows_wire_test.c`, `a_whole_reply_tail_is_pinned_byte_for_byte`):

```
01 01 00                      row, shape 1
02 09 00 "Removed.\n"         literal
01 02 00                      row, shape 2
02 07 00 "person "            literal
04 01 02 00 00 00 00 00 00 00 unsigned, key 1, 2
02 02 00 ": "                 literal
03 02 0b 00 "Old Example"     text, key 2
02 0a 00 "; removed\n"        literal
```

### The masked text cell and its two rules

`rows_text_masked(builder, key, text, rule)` writes tag 8, laid out as a text with one byte more, the rule. Spaced text
(tag 7) reproduces `resvtool` only; the masked cell is for the three other tools that show a user's text. Bytes are
masked one by one, so a multi-byte UTF-8 sequence (every byte 0x80 and above) is never touched, and the stored bytes
are the text as given: the renderer, and the flat form, apply the rule.

| Rule | Constant | Bytes 0x00 to 0x1F and 0x7F | Bytes 0x20 to 0x7E and 0x80 to 0xFF | Reproduces |
|---|---|---|---|---|
| 1 | `ROWS_MASK_SPACE` | a space | as they are | `postool_put_text`, `caltool_put_plain` |
| 2 | `ROWS_MASK_QUESTION` | `?` | as they are | `shifttool_put_shown` |

Any other rule value is refused when the cell is built (`overflow` is set, nothing is written, as for a text of more
than 65,535 bytes) and is `ROWS_MALFORMED` when a tail holding it is rendered. What stays with the view, as today: the
cut of `shifttool` to 64 bytes at a character boundary (the view passes the cut text), `caltool`'s refusal of text
that is not valid UTF-8 and its text for an empty name (the view decides both before it writes a cell).

The twin tests of `rows_masked_test.c` compare every byte value, alone and framed by ordinary bytes, with 256-entry
tables of what the tools write (`tests/masked_tables.c`). The borders do not let a test under `lib/view` depend on
`systems/club`, and those functions are not public, so the tables were produced and checked once by a linking
comparison, kept out of the tree: a test linked against today's `postool_put_text`, `shifttool_put_shown` and
`caltool_put_plain` rendered each byte 0 to 255 alone and framed as `ab<byte>cd`, in release and under the sanitizers,
and compared with the masked cell (rule 1 for `postool` and `caltool`, rule 2 for `shifttool`): 512 cases for each of
`postool` and `shifttool` all equal; `caltool` equal on the 256 cases of bytes 0 to 0x7F and a text of valid UTF-8
(the 256 cases of bytes 0x80 to 0xFF are refused by `caltool` as invalid UTF-8 and have no output to compare); the
`postool` and `caltool` outputs equal each other on every case both write. The tables are those tools' outputs.

## The builder

`rows` is the builder. Its fields: `bytes` (where cells are written), `capacity` (the bytes it may use), `used`
(bytes written or counted so far), `data` (data cells are written, "Rows as data"), `shown` (rendered bytes so far), `column` (rendered bytes of the current line),
`page` (set only while a data answer is made, "A read for a page"), `rows` (rows begun), `counting` (count only, write nothing), `overflow` (sticky), `flat` (the reply is written flat,
below), `reserved` (0). Every cell is all or nothing: a cell that does not fit in `capacity` is not written,
`overflow` is set, and every later cell writes nothing. A text or literal above 65,535 bytes, a text with a NULL
pointer and a length, a builder in filling mode without bytes, and a row past 65,535 rows set `overflow` too. A NULL
builder is ignored; a NULL literal is an empty literal.

### What it tracks, in both passes

Both passes run the same `fill`, so a view that decides on `shown` or `column` takes the same decision in both.

| Cell | adds to `shown` | `column` becomes |
|---|---|---|
| row | 0 | unchanged |
| literal, text | its length | the bytes after its last `\n` when it holds one, else `column` + length |
| spaced text | its length | `column` + length (a `\n` renders as a space) |
| masked text | its length | `column` + length (a `\n` renders as a space or `?`) |
| unsigned, signed | its digits and sign | `column` + the same |
| cents | its digits, sign and 3 | `column` + the same |

Widths are bytes, as today's padding code counts them. A cell that does not fit (or comes after an overflow) is not
written but still counts: that is what keeps the measuring pass and the filling pass equal when a view writes a line
past the measured end and then undoes it. A refused cell (too long, NULL bytes) counts nothing.

| Call | Does |
|---|---|
| `rows_shown(builder)`, `rows_column(builder)` | read the two counts (0 for a NULL builder) |
| `rows_text_spaced(builder, key, text)` | a spaced text cell |
| `rows_text_masked(builder, key, text, rule)` | a masked text cell under rule `ROWS_MASK_SPACE` or `ROWS_MASK_QUESTION`; any other rule sets `overflow` |
| `rows_pad_to(builder, column)` | spaces as one literal until `column` is reached; nothing when the line is already there or past it; a pad above 65,535 spaces sets `overflow` |
| `rows_unsigned_right`, `rows_signed_right`, `rows_cents_right` `(builder, key, value, end)` | pad so that the number ends at column `end`, then the number as its cell; no pad when it is as wide as `end` or wider |
| `rows_restore(builder, mark)` | with `rows mark = *builder;` taken before a line: restores `used`, `shown`, `column`, `rows` and `overflow`; `bytes`, `capacity`, `counting` and `flat` stay. In a flat builder `used` becomes 6 + the mark's `shown` and `rows` stays 1, so a mark from before the flat switch cannot cut into the flat head |

An aligned line (today's `closetool` profit and loss row: the label padded to column 35, a figure right-aligned in 10
columns after it), the whole view code of a row:

```c
static void close_view_pnl_line(rows *builder, const close_view_line *line) {
    rows_begin(builder, CLOSE_SHAPE_LINE);
    rows_text(builder, CLOSE_KEY_LABEL, line->label);
    rows_pad_to(builder, 35);
    rows_cents_right(builder, CLOSE_KEY_AMOUNT, line->cents, rows_column(builder) + 10);
    rows_literal(builder, "\n");
}
```

With an `end` relative to `rows_column` a figure wider than its field pushes the next one right, as today's
`closetool_put_column` does; a fixed `end` (`45`) aligns to an absolute column instead.

A budget loop (today's `list_reservations`: stop before 24,000 - 200 rendered bytes, then the "more" line):

```c
static void resv_view_fill_list(rows *builder, const void *subject) {
    const resv_view_list *list = subject;
    uint32_t index = list->offset;
    for (; index < list->count; index++) {
        rows mark = *builder;
        resv_view_line(builder, &list->items[index]);
        if (rows_shown(builder) > RESV_VIEW_BUDGET - 200) {
            rows_restore(builder, &mark);
            break;
        }
    }
    resv_view_more(builder, list, index);
}
```

## Measure, then fill

A view writes one `fill` function per reply and one handler per closing event. The handler:

```c
rows_reply reply = {.fill = people_view_fill_removed, .subject = &subject, .is_error = 0};
call_reply fixed = {0};
uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
unsigned char *tail = people_view_emit_call_reply(out, &fixed, bytes);
if (tail == NULL) return;
if (bytes > 0) rows_fill(&reply, tail, bytes);
ev_commit(out);
```

`rows_prepare` runs `fill` on a counting builder (capacity 2^32 - 1, so it measures every reply in full) and sets
the fixed part: `conn`, `is_error` (0 or 1), `rows`, `bytes`, `overflow` 0, and returns the byte count. `rows_fill`
runs the counting pass again to learn the form, then runs `fill` on a builder over the reserved tail with exactly that
capacity. `fill` must be deterministic over its subject (a view is pure, so it is). Nothing is allocated; the builder
is 40 bytes on the stack.

### The flat form

A row costs 3 tail bytes and renders nothing; a literal costs 3 bytes over its text, a text or a spaced text 4, a
number 10 for at least 1 rendered byte. The worst rows form of a 32,767-byte text is 32,767 one-digit numbers:
327,670 tail bytes, five times the tail. So the builder applies a rule itself. When the measured rows are above
`ROWS_TAIL_MAX` but `shown` is at most 32,767 (today's limit: a text buffer of 32,768 holds 32,767 bytes), the reply
is written **flat**: `rows_prepare` returns 6 + `shown` with `rows` 1; `rows_fill` writes one row of shape 0 and one
literal of `shown` bytes, sets `flat`, and every cell then writes its rendered bytes into that literal (digits, spaces
for a pad, spaces for the control bytes of a spaced text, the masked bytes of a masked text). The tail is at most 32,773 bytes and renders the same text.
Keys and shapes are lost in a flat reply; the text renderer ignores them anyway. `rows_begin` writes nothing in a flat
builder. Only a reply above 32,767 rendered bytes and above `ROWS_TAIL_MAX` tail bytes is flagged `overflow`.

| Case | `rows_prepare` | `rows_fill` |
|---|---|---|
| rows of `n` bytes, `n <= 65,488` | returns `n`; `bytes` `n`, `rows` the rows begun, `overflow` 0 | writes exactly `n` bytes into the tail |
| rows above 65,488 bytes, text of `s <= 32,767` bytes | returns `6 + s`; `bytes` `6 + s`, `rows` 1, `overflow` 0 | writes the flat form |
| rows above 65,488 bytes and text above 32,767 bytes (J15) | returns 0; `overflow` 1, `bytes` 0, `rows` 0 | not called (no tail) |
| no `fill` | returns 0; an empty reply, `overflow` 0 | not called |
| NULL reply | returns 0; `conn` set, `overflow` 1 | zeroes the tail |
| NULL fixed part | returns 0, runs nothing | |
| the second run writes more or less than measured | | zeroes the whole tail, so it renders `ROWS_MALFORMED` |
| `bytes` above 65,488, NULL tail or 0 bytes | | zeroes the tail (when above), else nothing; never writes outside `tail[0..bytes)` |

What a client then gets (D26): a reply flagged `overflow` gets today's internal-failure answer from Front. The cap
of the rows is a last resort: a view keeps its tool's 24,000-byte budget and its "more" line as today, so its rows
stay far below it.

## Rendering

`rows_render(tail, bytes, text)` appends the text of every cell, in order, to `text`. It treats the tail as untrusted:

| Result | When | The buffer |
|---|---|---|
| `ROWS_MALFORMED` | a NULL tail with bytes; `bytes` above `ROWS_TAIL_MAX`; a first item that is not a row; an unknown tag; an item whose head or bytes pass the end | unchanged, overflow flag untouched |
| `ROWS_TOO_LONG` | the rendered text is above `ROWS_TEXT_MAX` (32,768); a NULL buffer; a buffer already overflowed | unchanged, overflow flag untouched |
| `ROWS_TOO_LONG` | the text does not fit the buffer | content as before the call; the buffer's sticky overflow flag is set (`core_buf_t`'s rule) |
| `ROWS_RENDERED` | otherwise; an empty tail renders an empty text | the text appended |

The whole tail is checked before anything is written, so `ROWS_MALFORMED` wins over `ROWS_TOO_LONG`. Every item
moves at least 3 bytes, so the walk always ends. With a buffer of `ROWS_TEXT_MAX` bytes, as today's `text_[APP_TEXT_CAP]`,
the longest text is 32,767 bytes and a longer one is `ROWS_TOO_LONG`, exactly as a tool's text overflows today.

## Rows as data, for a screen

A screen (an A2UI document with paths) needs the values behind the text. The view keeps its one `fill`; a table beside it
gives the cells their names.

```c
static const rows_field week_columns[] = {
    {.name = "event", .shape = WEEK_NIGHT, .key = WEEK_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = WEEK_NIGHT, .key = WEEK_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = WEEK_POST, .key = WEEK_TEXT, .kind = ROWS_COLUMN_WORDS},
};
static const rows_list week_lists[] = {{.name = "posts", .shape = WEEK_POST, .parent = WEEK_NIGHT}};
```

| Kind | The cell in JSON |
|---|---|
| `ROWS_COLUMN_WORDS` | always a string, as the reply shows it (`-12.50`, control bytes masked), after the caller's cleaner |
| `ROWS_COLUMN_IDENTITY` | a number up to 9,007,199,254,740,991 on both sides of zero; above that its digits as a string, because a browser would round it; a text goes through mask and cleaner, and when they change anything it is the mark `broken` |
| `ROWS_COLUMN_PICTURE` | as an identity |
| `ROWS_COLUMN_SWITCH` | `true` or `false` for a number cell; a text fails the write |
| `ROWS_COLUMN_NUMBER` 5 | a whole number, also below zero |
| `ROWS_COLUMN_MONEY` 6 | whole cents; the cell must be one of cents (`rows_cents`, `rows_cents_data`), so that euros never pass for cents |
| `ROWS_COLUMN_DAY` 7 | the day's number since 1 January 1970 |
| `ROWS_COLUMN_MOMENT` 8 | seconds since 1970 in UTC |
| `ROWS_COLUMN_CLOCK` 9 | minutes after local midnight, 0 to 1439; any other value is the mark `broken` |
| `ROWS_COLUMN_STATE` 10 | the short word of a state, kept letter by letter as an identity is |
| `ROWS_COLUMN_LINK` 11 | `<thing>:<id>`; the thing is a name as of a column, the id 1 to 64 plain bytes without `/`; anything else is the mark `broken`. With `led` in `rows_words` the JSON holds what the caller answers, an address; no answer is the mark |
| `ROWS_COLUMN_SHARE` 12 | a part of a whole in thousandths, 0 to 1,000; written only by `rows_share`, a plain number in the JSON |

**A share.** `rows_share(builder, key, part, whole)` is its one writer. Both are signed, as money is. A `whole` of 0 or less writes nothing: the share is not known, which is not 0.
A `part` below 0 gives 0 and one above the whole gives 1,000. Otherwise the thousandths are cut off, but a part above 0 never gives 0 and a part below the whole never
gives 1,000. It is a data cell (below), so no text reply holds it, and no tool's answer in words. Words of pages (`lib/view/face`) say nothing
for it and lists and detail pages (`lib/view/facelist`) do not show it. The column takes an unsigned number up to 1,000 and no other cell.
It is never the target of `words_of`, and `told` is never asked about it.

**A share has the class of the figures it is worked out from** (a share of pay is `ROWS_CLASS_PAY`), because the figure can be worked out from it.
On a share, `words_of` names that figure when it is a column of the same shape. The table is sound only when that column is there, is of kind
`NUMBER` or `MONEY` and has the class of the share; no page is changed by it. With `words_of` 0 the figure is not in the row, nothing checks the
class, and a person judges it by reading. A bar measured against the largest night gives away all nights to whoever knows one of the sums, so it
is never shown to somebody who may see only some of them.

Kinds 5 to 9 take number cells, 10 and 11 text cells; another cell fails the write. A number above 9,007,199,254,740,991 on either side of zero is
the mark. **Words for numbers:** when the caller sets `told` in `rows_words`, it gets kind and value of every cell of kinds 5 to 9 and answers with the
words a person reads; the JSON then holds these. No words, or words that are not UTF-8, are the mark. Without `told` the JSON holds the number.

**Where a link leads.** A link column may name the one thing it leads to (`thing`), so a page can decide once for the column whether it is open.

**Label, rank, class.** A column says what it is called (`label`, 1 to 40 bytes on one line), where it is shown (`rank`: 1 always, 2 from a wide
window on, 3 only on the page of the thing) and who may see it (`class`: 1 open, 2 staff, 3 pay, 4 money, 5 guest, 6 contact, 7 special, 8 account,
9 signin). `account` is account numbers and nothing else; `signin` is a sign-in address. The three are told together or not at all, and kinds 5 to 12
must tell them: otherwise the table is not sound. `rows_table_told` says whether every column of a table does. Nothing here hides a column by its
class; that is the caller's work. A column of kind `WORDS` may set `words_of` to the key of another column in the same shape whose words for people
it carries; `0` means none (on a share it names the figure, see above). `rows_table_sound` refuses a non-zero `words_of` of words unless the target is another column of the same shape of kind `NUMBER`
to `STATE` with `words_of` 0, the same `label` and `class`, and no second column of words of that shape carries the same `words_of`.

- **Data cells.** `rows_text_data`, `rows_unsigned_data`, `rows_signed_data` and `rows_cents_data` write what a screen needs and the text does not show: an id, a hash, the
  address of a picture. They do nothing unless the builder has `data` set, and only `rows_collect` and a read for a page set it. So a text reply and its stored
  event are byte for byte what they were. `rows_render` refuses a tail that holds one (tags 9 to 12, laid out as text, unsigned, signed and cents).
- **`rows_collect`** runs the fill once into the caller's bytes. It never takes the flat form, which has no cells: what does not fit in
  the capacity, or in 65,488 bytes, is refused whole. A read with many rows stops by itself, as for its 24,000-byte budget.
- **A class left out.** With `classes_left_out` (a bit for each class) and `table` in the reply, `rows_collect` leaves out every cell of these classes, every
  cell the table does not name and every literal, before anything is counted. So a column that somebody may not see takes no room from what they do see,
  and its length changes nothing. Without a table such a reply is refused. `rows_data_closed` finds a cell of these classes in a reply all the same.
- **The table** is sound (`rows_table_sound`) when every name is 1 to 32 small letters, digits and `_`, starts with a letter and stands once
  in its row, every shape has one place, and rows lie at most three deep (`ROWS_LEVELS_MAX`). The view writes an outer row before its inner ones.
- **`rows_data_open`** checks table and tail once: cut items, unknown tags, an inner row without its outer row. Rows and cells the table does not
  name are left out of the JSON.
- **Nothing is left out in silence.** A table says in `left` what it leaves out on purpose: rows (`whole`: headings, a "2 more" line), cells (`key`),
  and fixed words of one kind of row (`words`, letter by letter). `rows_data_unnamed` finds the first thing that is neither named nor left: a row,
  a cell, the second cell with one name in a row, a literal with words in it, a rest of rows the table does not know. Every read that is a source
  has a test that calls it on a full reply.
- **A literal never reaches a screen.** `rows_literal(builder, " CANCELLED")` is seen in the text reply only. A state must be a cell. `words` is for
  labels that say nothing the cells do not say, such as " at ". Spaces, line ends and `,;:.()[]-/|"` alone are layout and need no entry; every
  other sign counts as a word.
- **Going on behind a row.** With `start` in the reply a look begins behind the outer row whose `id` is `start->after`; `before` says how many stand before it
  and `found` whether it is there. Not there: no row is written, and the caller asks again without it.
- **A shortened list says so.** A view that stops early, for its budget or a limit, calls `rows_rest(builder, shape, count)` after the last row it
  wrote: so many rows of that shape are missing. It writes nothing unless `data` is set, so the text reply does not change. `rows_data_rest` adds
  them up for one shape: in one outer row, or with the place `{0, data.bytes}` in all of them. The page must say the number. Every read that can
  stop has a test for it. Reserved for it is the shape `ROWS_SHAPE_REST`; a cell written after it belongs to no row and is found as unnamed.
- **One row at a time.** Start with `rows_place place = {0}`; `rows_data_next` gives the next outer row, `rows_data_text` one of its cells by
  name (to filter and count), `rows_data_write` the row as a JSON object. Every list of the table is there, also when it is empty; a column
  without a cell is not. Of two cells with one name the first counts.
- **`rows_words`** is needed for every write: `place` and `capacity`, bytes in which masked text is prepared; `shown`, the cleaner every text goes
  through (hidden marks, line breaks), with the kind of its column, so that it breaks lines in words and never in an identity; `shown_whole`, optional
  cleaner used instead of `shown` for columns with `whole` set to 1 (a long text of kind `ROWS_COLUMN_WORDS`, without `words_of`); a text
  that is not UTF-8 is handed to it as well, so that the view can note it, and `broken` stands in its place whatever it returns; `broken`, the mark
  that stands for a cell nobody can read. Without `place`, `shown` or `broken` nothing is written.
- **Rows a person can press in have an `id`.** The renderer keeps a held press and the focus on a row by the field `id` of its JSON. Without it they
  belong to the place, and a row that arrives in front moves them to the neighbour. So a table gives such rows, and every row around them, a
  column with the name `id`; it must be an identity. `rows_table_ids(table, shape)` says whether they have it. The view writes in it what the
  thing itself is called, such as the post with its channel, and never the number of the row.
- **A row whose button changes something has the shown state in its `id` too:** `12.telegram.` and 32 digits of the content's hash, `telegram.on`,
  `al-7.missed.open`. The renderer reads the values of a press when the finger lifts. If the row keeps its id while its content changes under the
  finger, the press sends the new hash, which fits, for a content the person never saw. With another id it sends nothing. Only the innermost row,
  the one that holds the button, does this. The rows around it keep the id of the thing, so that focus and place stay. No function here can see
  whether a view does it: every such read has a test that changes the state between two reads and compares the ids.
- **`rows_data_idless`** finds the first row of a table with `id` whose id is missing, not 1 to 64 signs of `A-Za-z0-9._-` (the row id of an address,
  `lib/view/pageaddress`, so "Show the next ones" can name it; no mask changes them, and the caller's cleaner must leave them alone too), or used before in the same list. Every read with an `id` has a test that calls it on a full
  reply, and the page calls it before it draws: a reply in which it finds something is not drawn. It compares each row with those before it in
  its list, so call it on the shortened rows of a page, not on thousands.
- **One broken byte costs one cell.** The cleaner gets valid UTF-8 only. A cell that is not, or a cleaner that gives back something that is not,
  becomes the mark, and the row stays. So does an identity or a picture's address that the mask or the cleaner changes at all: otherwise "ab" and
  "a<hidden mark>b" were both "ab", and a press on the second row reached the first. An identity or a picture's address that became the mark is found nowhere, so nothing can be done with it.
- `rows_data_write_bound` writes several rows as one JSON array, and of them only what `rows_bound` asks for: `columns`, one bit for each place in the
  table (the first 128, `ROWS_BOUND_COLUMNS`); `rows`, one bit for each outer row (the first 64); without the classes of `classes_left_out`, one bit a class.
  A list is there only when a column in it or in a list inside it is written. What is not asked for stands nowhere in the bytes. With every
  column and row the bytes are those of `rows_data_write`. A column that tells no class (0) is left out too. `rows_bound_misses` says whether a column was asked for that its class leaves out.
- `rows_data_write` returns false when there is no room or a switch holds text. Then the JSON must be thrown away.
- `rows_data_text` gives the bytes as they are stored, before mask and cleaner. A filter compares these.

### A read for a page (data mode)

One read has two answers: the text for Claude and data for a page. Bits 63 (a page) and 62 (a look) of the call's `conn` together ask for data (`rows_looked`); one of them alone does not, and the numbers of Claude's calls have neither. The
view gives both in one `rows_reply`:

| Member | Is |
|---|---|
| `fill` | the text, as before; nothing here changes it |
| `fill_data` | the same subject as data cells, written by hand beside the text; it is never made from the text, because a text uses one key for many meanings |
| `table` | the columns and lists of `fill_data` |

A view that has `fill_data` calls `rows_prepare` as before and then `rows_fill_asked(&reply, &fixed, tail)` in place of `rows_fill`. `rows_fill` writes
nothing (a tail of zeros) for a reply that has `fill_data`, so a view that forgets the change is found by its first test, in text too.

| Asked for data | `rows_prepare` | The page |
|---|---|---|
| `fill_data` is there | the data; at most 65,488 bytes, never flat; above that `overflow` | shows it |
| `fill_data` is NULL | one zero byte, `is_error` 1, also when the view still calls `rows_fill` | `rows_look_why` gives "not on a page yet" |
| the reply is a refusal (`is_error`) | no byte, `is_error` 1: words of a refusal never reach a page | says in its own words that it could not be read |
| no sound table, or more than 64 lists | `overflow` | could not be read |

- **At most 40 rows** (`ROWS_PAGE_ROWS`) of the outer shape, and of every list in each row around it. The builder stops by itself: row 41 and all
  that lies in it is not written, and one rest row says how many are missing. The fill writes all its rows and does not count.
- `rows_rest` in a data fill adds to that number, for rows the view never looked at. A rest is told up to 4,294,967,295.
- **Refused as a whole** (`overflow`), because something would be lost in silence: a literal or a pad, a row or a rest of a shape the table does not know, a
  cell before the first row, `rows_restore`.

**Closed reads.** `rows_sources_check` says whether the sources of an application may be used, and otherwise which entry is wrong. The start and a
test call it.

| Answer | `place` | When |
|---|---|---|
| `ROWS_SOURCES_CLOSED_LIST` | entry of the closed list | an entry without a tool or a reason; a tool that is not one plain name; an exception that is not a read of that tool; no list, but a count |
| `ROWS_SOURCES_SOURCE` | source | a read of a closed tool; a name that is not a read's; a table that is not sound; a read named twice; no sources, but a count |
| `ROWS_SOURCES_SOUND` | 0 | otherwise |

An entry of the list (`rows_closed`) holds the tool, one read of it that stays open, and the reason. **It fails closed:** with a list that is not
sound `rows_closed_why` gives a reason for every read.

## Reproducing today's layouts

Everything about a reply's look that is not a number is a literal the view writes: labels, separators, `\n`,
padding. Small values that today are formatted by a helper (a UUID, a day, `HH:MM`) are formatted by the view into a
stack buffer and written as a text cell, or built from cells (`HH` as a literal `0` when below 10 and an unsigned).
A view needs no helper of its own for widths: the four layouts of the tests are written with the calls above.

| Layout (test) | Lines of view code | With T541's width helper |
|---|---|---|
| section 5.3, the `people` replies (`rows_people_test.c`) | 64 | 64 (needed none) |
| today's `resvtool` booking reply (`rows_resv_test.c`) | 102 | 111 (its own control-byte splitter) |
| today's `closetool` profit and loss table (`rows_table_test.c`) | 107 | 127 + 36 of `tests/pen.c` |
| today's `list_reservations` page cut at its budget (`rows_budget_test.c`) | 108 | 108 + 36 of `tests/pen.c` |

Lines are the view's functions, from signature to closing brace; fixtures, oracles and tests are not counted.

## Tests

| File | Proves |
|---|---|
| `rows_wire_test.c` | every item's bytes, the implicit row, a whole reply's tail pinned byte for byte |
| `rows_align_test.c` | `shown` and `column` for every cell kind; `rows_pad_to` and the right-aligned calls at, before and past their column, at the largest and smallest values; the longest pad; a line undone in both passes; what restore keeps |
| `rows_flat_test.c` | 32,767 one-digit cells written flat in 32,773 bytes, 32,768 overflow, 65,488 bytes stay cells, every cell kind inside a flat literal, a budget loop in a flat reply, a mark from before the flat switch |
| `rows_spaced_test.c` | tag 7 against today's `resvtool_put_value` over all 256 byte values, its wire form, its limits, cuts inside it |
| `rows_masked_test.c` | tag 8 against `postool`, `caltool` and `shifttool` over all 256 byte values (tables, see above), its wire form and cost, `shown` and `column`, alignment after it, a flat reply, the rule refused at build time and rendered `ROWS_MALFORMED` for 0, 3, 4, 127, 128, 255, cuts inside it, restore across it |
| `rows_bound_test.c` | 40 rows of 60 columns with 5 bound; the same bytes as the whole answer; a class left out and a column without one; 64 rows and 65; 128 columns and 129; lists |
| `rows_build_test.c` | counting writes nothing, exact fit, all-or-nothing and sticky overflow, the 65,535-byte cell, NULL handling, the row counter |
| `rows_reply_test.c` | the fixed part; exactly 65,488 bytes passes, one more is the overflow flag with no tail; measure equals fill to the byte with guard bytes on both sides; a fill that disagrees zeroes the tail |
| `rows_render_test.c` | each cell kind's text at its edges, order, shapes and keys ignored, the 32,768 cap against today's buffer and a wider one, appending, NULL and overflowed buffers |
| `rows_malformed_test.c` | every cut inside an item, unknown tags, lengths past the end (exact-size arrays, so the sanitizers see any read past them), a cell first, a tail above the maximum |
| `rows_people_test.c` | section 5.3: every reply text of the `people` view |
| `rows_resv_test.c` | section 5.4: the `book` failure texts with the view's `\n`, and the whole booking reply of today's `resvtool` test, with control bytes in its values |
| `rows_table_test.c` | the profit and loss table of today's `closetool` test, both columns and one, a figure wider than its field |
| `rows_budget_test.c` | two crowded nights cut at the budget page by page, equal to today's algorithm written with `core_buf_t` on 192,452 bytes of text |
| `rows_collect_test.c` | the reply's bytes with and without data cells in the fill are equal; the data cells' wire form; no width; refused by `rows_render`; capacity, the 65,488-byte end, no flat form |
| `rows_share_test.c` | shares of small and the largest numbers, both ends, a loss, a whole of 0 or less, other cells under a share, no share in a text reply, no words column for it, the figure a share names and each refusal |
| `rows_columns_test.c` | which tables are sound: names, keys, kinds, label, rank and class, one place for each shape, three levels, no circle |
| `rows_words_of_test.c` | `words_of` pairs: valid targets, zero everywhere, each refusal reason alone, inner lists and separate shapes |
| `rows_kinds_test.c` | kinds 5 to 11 there and back, negative cents, the bytes of signed and money cells, never in a text reply; a cell of the wrong form; the largest number; minutes of a clock; links; the caller's words for a number |
| `rows_look_test.c` | one read in both modes, what only the text says is nowhere in the data; bits 63 and 62 together, neither alone; not on a page yet; a refusal; 40 rows and 41, also in lists; what a data fill may not do; 64 lists and 65; 65,488 bytes and one more |
| `rows_data_test.c` | the JSON of nested rows, empty lists, unknown rows and keys, masked words, exact numbers and their limit, switches, the cleaner and the kinds it gets, masks in every kind, the mark for a broken cell, nothing without a cleaner, the first of two cells, an inner row alone, every cut of a tail, no room |
| `rows_closed_test.c` | a closed tool closes all its reads but one; similar names stay open; the first fault among sources; every broken or missing list closes all |
| `rows_whole_test.c` | sound and unsound tables with `whole`; `shown_whole` called once for `whole` cells and fallback to `shown`; joins keep `whole` |
| `rows_rest_test.c` | a shortened list says how many are missing, in one row and in all, and never in a text reply; what a table does not name is found, what it leaves out on purpose is not |
| `rows_ids_test.c` | whose rows have an id, in the row and around it; an id is an identity; the same id twice in a list, also as number and text; missing, empty, too long, not plain |
| `rows_data_fuzz.c` | arbitrary tails and built rows: opened or refused; the first thing without a name and the first row without an id as a second model finds them; what is written is JSON for another reader (`jdom`), with one element for each outer row |
| `rows_render_fuzz.c` | `rows_render` over arbitrary tails, and over arbitrary bytes wrapped as a spaced text, as a masked text with every rule byte and as a flat literal: a defined result, nothing written unless rendered, the same result twice, a small buffer agrees, wrapped bytes render as the model says |
| `rows_model_fuzz.c` | rows built from generated cells (all kinds, pads, right-aligned numbers, marks and restores, masked texts, runs of small cells that force the flat form) through `rows_prepare` and `rows_fill` with guard bytes, rendered and compared with a model formatted by `snprintf` |
