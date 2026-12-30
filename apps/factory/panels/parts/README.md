# `apps/factory/panels/parts`

The few functions that all panels of the factory draw with, on the pen of `lib/view/panels`. Pure. They use only parts of the basic catalog and the
`Dialog` of the overlay catalog, because the renderer does not draw the rows of its work catalog yet.

| Function | Parts drawn | What it gives |
|---|---|---|
| `parts_head` | 3 | `head`: the sentence of the panel, and below it the project and the age |
| `parts_list` | 2, and 6 for each row, 7 with `says` | `rows` and `more`: at most 12 rows with title, a sentence (`says`), second line, the word of the state and one press; `more` counts the rest |
| `parts_pair` | 3 | a name and its value |
| `parts_figure` | 3 | a pair with a number and its unit, or "not known" |
| `parts_button` | 2 | a button with one press |
| `parts_question` | 8 | `ask`: a question over the page |

The names `head`, `rows`, `more` and `ask` are fixed: a panel has one head, one list and one question, and names them in the `children` of its
root. A function answers how many parts it drew; the panel adds 1 for its own root, and `parts_max` of its row in `lib/view/panels` needs 1 more for
the list around it. `PARTS_LIST` is a full list.

What is wrong is refused with `A2UI_VIEW_BAD_ARG` in the pen: an unsound head, a figure without a unit, a row without a second line, more
than 12 rows, a total below the rows, a question that does not say what happens and what stays, a press with more than 4 values.
**One refusal empties the whole page, not only this panel**, and so does a text that is no valid UTF-8. So a panel looks at `panel_sound` first
and draws nothing for unsound facts, and every text from outside goes through `panel_words_set`, `panel_project_set` or `panel_text_set` where the
facts are filled. A row without a title is no fault of the panel: it is drawn as "No title".

More names are taken inside: every name that begins with `head_`, `row`, `ask_`, and `NAME_n`, `NAME_v`, `NAME_t` of a pair or a button NAME.

## The plain form

For a page that is read on a phone and stays open for days. The set of its components never changes, also without rows, because a surface that
loses a component is thrown away and drawn anew, with the open tab, the place and what somebody has typed. `head.plain` leaves the count and the age to the page: the head is empty, or one sentence when there is nothing or
nothing is known. A list with `plain` has bold titles, no word of the state, the full width and a hairline between its rows (`juiRows`), its words in a `Row` with a weight so that they begin at the left edge in every window, also where a button centres its child: 5 parts for
each row, 6 with `says`.

## States

`parts_look_of` is the one table of the 12 states with their word and tone. Yellow (`warning`) is only *Needs you*, red (`error`) only *Stuck* and
*Failed*, green (`success`) only *Done*. All others are plain or quiet, also *Too slow*. The word always stands there.

## Presses

A press is `NAME.WORD` with texts as its context; a row sends its `id` as `row`. Never put an age, a time or a count into it: a press whose context
changed since the drawing is refused by the window.

## The question over the page

"Leave it" stands before the button that does it, and the renderer gives the focus to the first button of a dialog, so Enter alone does nothing.
The tests hold the order; they do not run the renderer. Escape closes the dialog in the window without telling us. That is why `number` is part of
the path of its state: whoever opens it again counts `number` up, and it opens. The renderer's dialog is at most 480 px wide.

Not here yet: a bar with a mark, a table, a sign in front of a row.
