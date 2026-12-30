# `newmark`: "New for you", with the two answers

A change goes live first for the person who asked for it. This module makes the parts of a page that show it to this person and to nobody else,
and brings the person to the one question: to more people, or send back. Pure: no clock, no storage, no switching. The caller owns the memory:
one `newmark_view` (begins as zeros) and one `answerbar_bar` for each signed-in session, one `newmark_sheet` and one `newmark_press` for all.

## The lines an application needs

```c
newmark_marks marks = {.person = signed_in, .changes = changes, .change_count = count, .drawn = open_panels, .drawn_count = open, .busy = other};
if (newmark_any(&marks)) children[number++] = "newmark";                 /* at the top of the screen */
newmark_line(&marks, &view, &sheet);
if (newmark_has(&marks, place)) newmark_sign(&marks, place, "searchC_new", &sheet);   /* beside the title of the place */

if (newmark_read(&event, line, &press)) newmark_take(&view, &marks, &press);          /* then draw the page again */
```

Only in the application where the question stands:

```c
if (newmark_decision(&marks, &view, &asked)) answerbar_show(&bar, &asked.decision, &moment);   /* moment.newest: the hash that is live now */
else if (!marks.busy) answerbar_close(&bar, &moment);
if (!marks.busy && answerbar_take(&bar, &pressed, &moment, &given) == ANSWERBAR_GIVEN &&
    newmark_answer(&view, &marks, &given, &record) == NEWMARK_GIVEN) store(&record);
```

`busy` is true while a decision of another area, none of these changes, stands in the one answer bar of this session: the lines above then
leave the bar and its presses to that area. `person` is the signed-in person and never comes from the page; without one it is 0. `asked` must
live as long as the bar draws it. When `newmark_answer` says `NEWMARK_CHANGED`, tell the bar `answerbar_stored(..., false, ...)` and show the
decision again. The remark in a record points into the view.

## What a person sees

- **Sign** beside the title: "New for you", 2 components. `drawn` names the places that are in sight, and each of them gets its sign.
- **Line** at the top for a change without a sign in sight: "New for you: Search by place". Never both, never neither. When two changes name
  one place, the first has the sign and the second the line.
- **A press answers nothing.** It opens the sentence with the two answers. "Not now" closes it; the mark stays.
- The question stands **here** (`elsewhere` is empty): the answers stand in the answer bar, a field for a remark at the top. A remark that was added
  makes "Send back with 1 remark" the only answer, as the bar does it everywhere.
- It stands **in another application**: two links, `ADDRESS?open=QUESTION-more` and `-back`, and nothing else. The remark is written there.
- After the answer the caller sets `state`, and one line says "Goes to more people", "Off for you again" or "Taken back by itself". Leave the change out of
  the list when the page was sent and a late press can no longer come (a minute is enough); that ends the line.

| Rule | How |
|---|---|
| R1 | For everybody else, an owner too, and for person 0 nothing is drawn, and no press does anything |
| R2 | There is no clock here: without an answer nothing changes and nothing goes out |
| R3 | The record has the hash that was shown. When it is not the live one any more, there is no record: `NEWMARK_CHANGED` |
| R4 | "To more people" is offered only when the next step is known: at least 2 people, at most all |
| R5 | With an address there is no decision for the bar, and no record |

## Limits

- 4 changes for one person at a time, in the order of the list; a fifth waits. 0 to 4 places of 1 to 64 bytes. A sentence of 1 to 80 bytes.
- An address has at most 96 bytes: `https://`, a host, `/`, small letters, digits and `. - : / _ ~`. No name before the host, no `?`.
- A remark has 1 to 2,000 bytes without the blanks around it. A longer one is not added, and the page says so; nothing is cut.
- A change that is not sound (`newmark_sound`) is not drawn. Ask when it comes in; a missing mark says nothing.
- The parts of `newmark_line` need `NEWMARK_COMPONENTS`, `NEWMARK_PROPS`, `NEWMARK_DATA` and `NEWMARK_TEXT` on top of the page's own, a sign 2 components
  and at most 8 props. They come and go with the change, and then the page is sent anew; while a change waits only data and signs change.
- `touch` asks for the passkey for "To more people" only. Taking back is always easy.

## Tests

| File | What |
|---|---|
| `newmark_rules_test` | R1 to R5, and that no press but the main button of the bar gives a record |
| `newmark_page_test` | sign and line, news, the card, the links as text, busy, a foreign decision in the bar, two and five changes, the largest page |
| `newmark_drawn_test` | the page as it is drawn, from the root through children and templates: what a person reads, and presses made from the drawn `action` |
| `newmark_press_test` | remarks, the passkey, what is no press, what is not sound |
| `newmark_fuzz` | up to 64 steps with a changing world: records only here, for this person, for the live version; sign or line, never both |
