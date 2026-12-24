# `screenframe`: what the server puts around a screen, and the page that asks

A pure module: no clock, no random numbers, no files, no rights. This first part answers one question: **can this page surely show this text?**
If not, nobody can say *Yes* there.

## Use

1. `screenframe_signs_read(signs, file, arena)` reads the list of signs that belongs to the renderer's bundle, once at the start. It is whole, or
   it is empty and the answer is false.
2. `screenframe_letters` names the list, the family and the weight in which a text is drawn. `of_this_page` is true only when the page that
   asks draws with the bundle this list came with. After a deploy an open page still draws with the old one.
   `as_they_stand` is true only when that page draws words sign for sign: `# Friday` with its `#`, `*` and `_` too. A renderer that reads
   Markdown out of a text shows another text than the one that goes out. Without both, everything is `CANNOT`.
3. `screenframe_judge(letters, text)` judges the **whole original text**, never a line or a part of it.
4. `screenframe_text_part(text, room, part)` gives one part of a long text, broken into lines. False means: no *Yes*. It judges the text itself.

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

## Lines

- The page tells how many letters wide its line is (`line`, 6 to 80). Lines are broken at 90 % of it: after a space, otherwise inside the word.
- The width of a sign in the list holds its kerning (the most it can add) and the rounding of the renderer, for letters of 8 pixels and more. So
  the sum is never less than what is drawn. The 10 % are for the page's layout, which the server does not know.
- A **piece has at most 21 lines.** The renderer draws at most 64 lines of one text and leaves out the rest without a sign. Were the told width
  wrong and each line broken into three, the piece would still be whole.
- A part has at most 2,000 bytes and 64 pieces, a text at most 8,192 bytes and 99 parts.
- A piece can be one line long and begin with any sign, also where the break is ours. Nothing is escaped.
- What is written is compared with the text, letter by letter. Only our own line ends come on top. **Known limit:** nobody can see on the page
  which line ends are ours and which are in the text. The page has to say that long lines are broken to fit.
- A list with a sign wider than 4 letters is refused, so that every sign with its kerning fits into the shortest line.

## The list

The shape is version 1 of `signs-<hash>.json` in the renderer's bundle (JUI, `docs/web-driver.md`). Only `src/screenframe_signs.c` knows it.
The file is taken whole or not at all: ranges in order, every `maxKerning` for a sign of the ranges, all lists there.

- `drawnAsNothing` and `drawnOnlyAtBreaks` are the second lock: such a sign is `HIDDEN`, unless it is a line end or a space. A tab, like every
  control sign, is `CANNOT`: the renderer would draw "a", tab, "b" as "ab".
- `drawnAsSpace`: other kinds of space look like a space, so they are `SHOWN`, unless `json_utf8_hidden` or the second lock has them.

`tests/signs.json` is made up. `tests/signs-b935cb0617ff.json` is the renderer's own, from JUI 618515377, unchanged.

## Tests

| File | What |
|---|---|
| `screenframe_signs_test` | good list, cut short, another version, wrong faces, ranges, kerning and blanks, too many signs |
| `screenframe_judge_test` | every row of the table above |
| `screenframe_lines_test` | breaks, pieces, parts, widths not told, a room too small |
| `screenframe_real_test` | the renderer's own list: its hash, its counts, ordinary posts, and that all it draws as nothing is hidden for us |
| `screenframe_fuzz` | any text: the parts together give the text again, or it is refused; any file: a whole list or none |
