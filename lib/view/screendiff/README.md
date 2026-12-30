# screendiff: what differs between two documents of a page or a block, in sentences

Pure: no clock, no files, no state, no allocation. It reads two documents and says in words for a person what changed. It is worked
out from the documents alone; what somebody wrote about a change plays no part.

| Function | Result |
|---|---|
| `screendiff_read(&ask, scratch, &found)` | true when both are read; `found` holds the lines. An empty `before` is a new page or block |
| `screendiff_shown(&found)` | how many lines are held, at most `SCREENDIFF_LINES`; `found.count` counts all |
| `screendiff_words(&found, index)` | one sentence |
| `screendiff_more(&found, shown, &out)` | "And 4 more changes, 1 of them in what its buttons do, ...": how many are left out and how many of these weigh. Nothing when all are shown |
| `screendiff_tell(&found, &out)` | the whole list, with the small name of a block in parentheses behind its line |

`ask.title` gives the title of a page, a block, a setting or a deed by its small name. Where it knows none, the small name stands in
the sentence with spaces for `_`. `book/` (`screendiff_book_read`) gives the titles from the documents that stand now, from those of the program
and from the deeds of the program.

## Rules

- Nothing is silent: a value that differs and has no sentence of its own is still named by its key or counted
  ("The way it is drawn changed: 2 parts are changed.").
- The order of keys, spaces and a value that is left out where it is empty or false are no difference.
- `found.weighty` lines come first: who may see it, where it opens and leads, which block is taken off a page, what a button is called,
  does and sends, under which condition something is shown or can be pressed, what is read and how lists are joined. They are never
  hidden behind "more" without being counted there. That holds for each form of a block, also the one for phones.
- A button is told as a person sees it, its words and what it does together: "The button "A" is called "B" now. It still leads to ...".
  It does not matter whether the words changed or another part stands in it. All words inside a button weigh, also those that
  enter or leave it: "The words "for good" no longer stand in the button "Delete".", "Words from "how many" stand in the button "Delete" now.",
  and for words with no plain name "Words made from the data stand in the button "Delete" now."
- A condition belongs to its part: a part that comes with a condition, goes with one, or is put around others says so. One comparison
  of one value is told in words ("shown only when "posts" is more than 50"), for a compound one only that it is there, gone or another.
  When the parts under a condition are others, that is told too.
- A part without words of its own is told by its kind and the title of its block: "A text in "Earlier nights" is shown only when ...". Its small
  name stands only in parentheses behind the line of `screendiff_tell`, never in `screendiff_words`.
- Of words made from data every branch that changed is told; what has no plain words is counted.
- Each change stays one line: `blockpage_clean` makes a space of every line end and control sign in the words of a document and leaves
  out the signs that are not seen or turn the direction of writing. A small name with such a sign is not put behind the line.
- A phone form and a form while buttons are on are compared as a person sees them. A part that the form does not write itself is the one
  of the document, and it stands there only when the form still leads to it from `root`. Which buttons and conditions stand is compared for
  each form: "On a phone: The button "Posts" is gone (it leads to the posts).", "On a phone: The condition of "Posts" is gone: it was shown
  only when "posts count" is more than 0." Their lines begin with "On a phone: " and "While buttons are on: ". What changes in the
  document itself is told once, without such a beginning, also when a form writes the same part and leaves out or carries the same.
- A form that keeps what the document gave up says so beside the line of the document, and that line weighs too: "On a phone: The button
  "Posts" stays as it was (it leads to the posts).", "On a phone: The condition of "Posts" stays as it was: ...". That holds for a button that
  is gone, does something else, has other words or can be pressed at other times, and for a condition that is gone, new or another.
- When the room does not suffice nothing is answered: `screendiff_read` is false, never a list with something left out.
- A document cannot say whether a deed is asked once more: that stands with the deed, not in the document.
- `found.entries` marks each block of the later page and `found.menu` its entry in the menu: the same, changed, moved or new.
  `found.in_menu` counts the lines that nobody sees on the page itself, only in the menu or in the list of pages.
- Only blocks that really moved against the others are told as moved, and marked as moved: the fewest that explain the new order. Numbers stand
  there only when the move alone made them: `"Links" moves to second place (was fourth).`. When blocks came or went above it, or others moved
  too, a move is told by the nearest block it passed: `"Links" stands before "Money" now.`. Top and end are always said, the number behind them
  only when it holds.
- The sentences are plain text. They hold words of documents, so whoever draws them must not read them as a formula or a link.

## Known limits

- Of a block that is new on a page the settings, the width and the title there are not told, only its place. Of a page that comes into
  the menu, or is new, the place beside another page is not told.
- Of a block that is wholly new the conditions are not told, only who may see it, what it reads and what its buttons do.
- What stands inside a button or under a condition is followed through the first 48 parts.
- A text outside a button that a phone form leaves out or shows again is only counted as a changed part. A button that is new in the
  document is told, but not that a phone form leaves it out.
- When a form writes a button or a condition itself, and it goes, comes or changes there and in the document alike, that is told for both.
- Of the changes in one document or page the first 20 are told and the rest is counted, with the number of those that weigh. A line that says
  what a phone keeps can be among those that are only counted. A line that the document and a form have alike is counted for both there.
- A block that stands twice on a page is compared in the order in which it stands. A move is not told by such a neighbour; when there is no
  other, the line only says that the block stands further up or down among the others.
- Of a chart the title, the values, the names of the points, the unit and the words for a number that is not known are only counted as
  a changed part. A `Series` that is new or gone is counted too; its label is told as words. A chart has no
  condition of its own; one around it is told as of "a part".
- `children.path`, the list a part repeats itself for, is counted as a changed part and not named.
