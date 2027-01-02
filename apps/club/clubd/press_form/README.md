# press_form

One way from a press or a filled form to the command of a tool. No C per button: an action is opened by one row of `front_press_names`
(`systems/front/system/front_press.c`) with a reason, and by its row in the rules of `press.book`.

What an action is comes from what is written once elsewhere:

| What | From |
|---|---|
| fields, limits, choices | the JSON Schema of its tool, with the hints of its row (`lib/view/pressfields`) |
| the word of the button, the way back, the warning | its deed (`apps/club/face/deeds`) |
| who may do it | its need (`front_needs`), asked for the person at the press and again at the yes |

`press_form_tap` takes, in this order: fields the action does not have, or that only the server fills, are refused; the right; the faults, each at its
field; then the question, or the command at once for `FRONT_PRESS_AT_ONCE`. The question is written by the server: what was given, and for the
actions with a look (`press_form_look`) what stands now. A look also sets what only the server may say, such as `confirm` and `seen`. `press_form_keep` checks that the merged arguments together with those server-set fields fit within `PRESS_FORM_ARGS_MAX` (4,096 bytes) before opening a question.
`money.fill_costs` marks `lines` with `PRESSFIELDS_HINT_KEEP_ROW`, verifies the single-row `head` id hash against `view_table_sheet_head_id`, limits one save to 24 filled cells, and writes only `fill_costs` arguments via `sets_replaces`.

What is done at once comes only as `tap`, `thing` and `seen`, as the row gave them. The same action with named fields is refused.
The server does not remember what a page has shown to whom: it checks that this person may see the thing and that `seen` is what stands now.

The number of the question comes from `press_ask_open_one`; without one no question opens.

`press_form_yes` counts once, not before 1.5 s, for five minutes, for the same person. It looks again: when the text of the question would be another one
now, nothing is done and the person is told so. Questions live in memory only; a restart ends them.

`screens.keep` is the only way in which a new page is kept. Its question names who may open the page, read from the `need` of the try; when this
cannot be read, no question opens. Rights whose area is not in use (`may_area.armed`) open a page to nobody, and the question says so. The tool looks at the mark of the press in the number of the connection. Only `clubd_press`
sets it; a call over MCP has the number of its socket and no argument for it (`page_press_keep_test`). No document can place this button: it is not
in `club_presses`.

The question about a try names the page or the block by its title, not by the number that was pressed. `screens.drop` throws away a try that waits, never an earlier version: the look finds no try behind any other number. No document can place it either.

`press_form_tell` (target `:tell`, not in the program) writes an action with its fields as JSON, for a guide.
`page_press_form_test` sends a form that exists only as a document
(`tests/forms/enter_income.json`).
