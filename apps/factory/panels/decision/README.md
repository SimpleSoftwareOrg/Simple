# `apps/factory/panels/decision`

One panel for deciding about a finished or failed run without letting a press hit a different patch than the one shown. Pure: no clock, no state, no allocation.

## Functions

| Function | Returns |
|---|---|
| `decision_draw(pen, facts)` | Draws the head, title, status and ending, run and try, points ("The agent says so itself."), checks, pull request, change, marks, open-first hint when needed, protected files right before the end, `refused`, and `parts_question` when `asks` is set. No answer button: those belong to `lib/view/answerbar`. |
| `decision_answers(facts, room, decision)` | Fills `answerbar_decision` for `answerbar_show`: `work` is `run`, `shown` is the full 32-byte digest, `unchecked` is `not_checked` (capped at `ANSWERBAR_COUNT_MAX`) when known or `1` when not, silence is `"it waits for you."`. Order: Publish, Try again, Send back with a note, Discard (`lasts`, `ANSWERBAR_ABOUT_DELETION`). |
| `decision_take(now, press, order)` | Judges a press against current facts: `DECISION_ORDERED`, `DECISION_OPEN_QUESTION`, or `DECISION_REFUSED` with `order->sentence`. |

## Presses

| Case | Result |
|---|---|
| Another `run` or any byte of `digest` differs | Refused first: `"There is a newer one. Look at it first."` |
| Action not in `can`, or Try again on a non-failed run | Refused: `"This is not possible any more."` |
| Publish without `PANEL_HAS_CHANGE` or without every part opened | Refused: `"Open every part of the change first."` |
| Publish or Discard without `agreed` | `DECISION_OPEN_QUESTION` (no order) |
| Publish or Discard with `agreed` | `DECISION_ORDERED` (all rules checked again) |
| Send back | Note passes byte-for-byte unchanged (`<= 2048` bytes); blank refused with `"Write what should change."`; longer refused with `"The note is N byte(s) too long."` (`order->extra`), never cut |
| Try again | `DECISION_ORDERED` without a note; only for `PANEL_ENTRY_FAILED` |

## Rules

- Unsound facts (`panel_sound` false, `kind` other than `READY` or `FAILED`, `opened > parts`, all-zero `change.digest`, `guarded_total` below non-empty `guarded` names): no answers, every press refused, nothing drawn. Exception for `panel_kit_judge`: when `head.total == 0` and `kind == PANEL_ENTRY_NOT_SAID`, `decision_draw` draws `head` only so the panel shows its empty or not-known sentence.
- Missing bits in `has` show `"not known"` (marks: `"Nobody looked for keys yet"`; protected files: `"Not known whether it touches protected files."`), never `0`.
- Protected files stand directly before `refused` (or the end) and inside the Publish confirmation question (`ask_happens` counts any name that does not fit as `N more`).
- `"Live only for you"` is never drawn.
- `decision_order` holds what `run.again.asked` needs (`run` -> `run_id`, 32-byte `digest` -> `patch`, `note` up to 2048 bytes). Whoever composes the page supplies `call_seq` and `source` and sends the order; `run.order` checks it again.

## Not here

Other decision kinds, 10-second undo, Later, Ask, attachments, passkey, golden pictures, and multiple width forms.
