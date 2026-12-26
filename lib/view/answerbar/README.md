# `answerbar`: the answers of a decision, at one fixed place

A pure module. It draws the answers of one piece of work under whatever a screen shows, and reads the press. It is certain that a yes belongs
to what the person saw. Memory, clock and random numbers come from the caller. Nothing is stored here, and an answer is not a permission: the caller
sends it through the same path as every other caller, where rights and hash are checked again.

## Use

1. `answerbar_init(bar, book)`: one bar for each viewer, one book of `screenasks` for all.
2. `answerbar_show(bar, decision, moment)` whenever the page is made. The same decision keeps the choice, another one starts anew. False: the
   decision cannot be shown safely, and the bar is empty.
3. `answerbar_draw(bar, decision, sheet)` adds the parts to a surface. The caller puts the component `answerbar` at its fixed place, outside of
   what scrolls. The surface needs `ANSWERBAR_COMPONENTS`, `ANSWERBAR_PROPS`, `ANSWERBAR_DATA` and `ANSWERBAR_TEXT` on top of its own.
4. `answerbar_read(event, line, press)` takes a decoded line of the page; `answerbar_take(bar, press, moment, given)` acts on it.
5. After `ANSWERBAR_GIVEN` the caller stores `given` and says how it went with `answerbar_stored(bar, &given.number, ...)`.

`moment` holds the signed-in person (never from the page), a clock in milliseconds, 128 fresh random bits for each call, and `newest`: the
hash the work has at this moment. `answerbar_show` does not read `newest`.

| Told | Then |
|---|---|
| `NOTHING` | too early, an old page, another person, or nothing is open |
| `REFUSED` | this answer was not offered or not chosen |
| `CHOSEN`, `AGAIN` | draw the bar again; it says what to do |
| `CHANGED` | the work has another hash: show the newer decision |
| `TOUCH` | ask for the passkey, bound to `bar->number`; then `answerbar_touched` |
| `GIVEN` | store `given` |

## Rules

| Rule | How |
|---|---|
| R1 | Nothing is chosen beforehand. Until then the main button is grey and says "Choose 1 or 2 first" |
| R2 | The press carries the number of its question, and the question holds the hash that was shown. It is compared with `newest` at the press and again at the touch. Other words, other consequences or another count of unchecked things are another decision too |
| R3 | `touch`: the touch must come after the press and within 2 minutes. "Done" stands there only after `answerbar_stored(..., true, ...)` |
| R4 | `answerbar_layout_fits` is false for a layout with a panel whose name begins with `answerbar`. A press counts only from the bar's own components, with its number |
| R5 | For the first 500 ms of a decision presses do nothing, not even start a wait |
| R6 | The main button holds the words, what is unchecked, what follows, "This cannot be undone." and "It asks for your passkey." An answer without `follows` is refused |
| R7 | About money, rights or deletion, or with an answer that `lasts`: "it waits for you", whatever `silence` says. `answerbar_waits` tells the same to the caller |

- **Remarks** are a choice: the main button is "Send back with 2 remarks" and the other answers rest. Remarks without an answer to send back are
  refused. Another count while the bar waits for the passkey takes the press back: that touch does nothing, and the bar asks again. A remark
  written while the answer is being stored counts only when it was not stored. After "Done" the bar no longer asks for remarks.
- **A yes counts from 1.5 s** after the question was opened, and a question lives 5 minutes (`screenasks`). An earlier or later press sends nothing; the bar says so
  and asks once more.
- **Silence is not part of what was seen.** Its words may change ("in 5 minutes") without a new question.
- **Keys:** `1` to `5` choose, `Mod+Enter` answers. Plain Enter works on the button that has the focus. As a shortcut of the main button it would also answer
  while another button or a link has the focus.
- **The page stays.** All 21 components are there for every kind of decision, and only data changes. The place of an unused answer is an empty list.

## Tests

| File | What |
|---|---|
| `answerbar_rules_test` | each rule by its number, read from the drawn parts |
| `answerbar_touch_test` | old, late, failed and foreign touches; remarks during the wait; not stored |
| `answerbar_take_test` | not offered, remarks, too quick, too late, other people, the clock |
| `answerbar_sound_test` | what is refused, and what counts as another decision |
| `answerbar_page_test` | every kind after every kind, the largest bar, a tap through the drawn event, condition and value to the answer |
| `answerbar_read_test`, `answerbar_read_fuzz` | what is a press and what is not |
| `answerbar_fuzz` | up to 120 steps: an answer only for the shown hash, the chosen place, after the waits, with its touch |
