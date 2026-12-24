# lib/view/layouthistory

The present layout of a screen, up to 15 earlier ones, and the way back to the standard. Pure; the caller owns the history (10,956 bytes)
and the room for one change (1,748 bytes), because a function may use 512 bytes of stack only.

| Part | Content |
|---|---|
| `layouthistory_begin` | a history whose present text is the standard, at revision 1; a standard that is no layout is refused |
| `layouthistory_text` | the present text |
| `layouthistory_change` | applies one line to the present text, or gives the reason of the refusal |
| `layouthistory_put` | a whole layout becomes the present text as one step, or the reason of the refusal |

## Rules

- A line is a change of `lib/view/layout`, or `undo`, or `standard`.
- `base` is the revision the person saw. Any other than the present one is refused as `LAYOUT_OLD`, so of two windows the slower one loses.
- Every accepted line counts the revision up by one, `undo` too. A refused one changes nothing.
- `open PANEL` is no step: it changes the present text and every kept one in which the panel stands. So `undo` keeps the choice of the open tab.
- `undo` goes one step back. The 16th in a row is refused as `LAYOUT_NO_STEP`. There is no redo.
- `layouthistory_put` is one step too, however many lines led to the layout. It expects a tree made by `lib/view/layout`.
- `standard` is a step like any other and can be undone. So can an accepted change that leaves the text as it was.
- With 15 steps kept, the oldest one goes.
- A text of 640 bytes, the most `lib/view/layout` takes, has room.
- Unused bytes are zero, so the history can be part of a folded state.

## Tests

`layouthistory_test`: undo after every kind of change, the standard, old and future revisions, the 16th step back, a text of 640 bytes, the open tab, a whole
layout as one step, refusals.
