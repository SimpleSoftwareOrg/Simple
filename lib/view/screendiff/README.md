# screendiff: what differs between two documents of a page or a block, in sentences

Pure: no clock, no files, no state, no allocation. It reads two documents and says in words for a person what changed. It is worked
out from the documents alone; what somebody wrote about a change plays no part.

| Function | Result |
|---|---|
| `screendiff_read(&ask, scratch, &found)` | true when both are read; `found` holds the lines. An empty `before` is a new page or block |
| `screendiff_shown(&found)` | how many lines are held, at most `SCREENDIFF_LINES`; `found.count` counts all |
| `screendiff_words(&found, index)` | one sentence |
| `screendiff_more(&found, shown, &out)` | "And 4 more changes.", and whether a weighty one is among them. Nothing when all are shown |
| `screendiff_tell(&found, &out)` | the whole list, with the small name of a block in parentheses behind its line |

`ask.title` gives the title of a page, a block, a setting or a deed by its small name. Where it knows none, the small name stands in
the sentence with spaces for `_`. `book/` (`screendiff_book_read`) gives the titles from the documents that stand now, from those of the program
and from the deeds of the program.

## Rules

- Nothing is silent: a value that differs and has no sentence of its own is still named by its key or counted
  ("The way it is drawn changed: 2 parts are changed.").
- The order of keys, spaces and a value that is left out where it is empty or false are no difference.
- `found.weighty` lines come first: who may see it, where it opens and leads, what a button does and sends, under which condition
  something is shown or can be pressed, what is read. They are never hidden behind "more" without being said.
- A phone form and a form while buttons are on are compared as a person sees them: a part that the form leaves out is the one of the
  document. Their lines begin with "On a phone: " and "While buttons are on: ".
- A document cannot say whether a deed is asked once more: that stands with the deed, not in the document.
- `found.entries` marks each block of the later page and `found.menu` its entry in the menu: the same, changed, moved or new.
  `found.in_menu` counts the lines that nobody sees on the page itself, only in the menu or in the list of pages.
- The sentences are plain text. They hold words of documents, so whoever draws them must not read them as a formula or a link.
