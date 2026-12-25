# `marks`: a remark at a place of a mockup

A person presses a button in a mockup and writes "too small". This package makes a mark from the press and writes one line for the agent that
repairs the mockup: which part of which page is meant, and what the person wrote. Pure; memory comes from the caller, and nothing is stored.
All text is slices: **the bytes belong to the caller and must stay as long as the list.** A list of zeros is empty. One list holds the marks
of one page of one variant. Names of parts are those of the mockup's file, without a prefix for the variant.

- `marks_take(list, press)` adds a mark, or says why not. A refused press changes nothing.
- `marks_find(picture, place, parts)` names the part at a place of a picture, from a list of boxes.
- `marks_text(mark, text)` adds the line for the agent. Without room it returns false and the text is as before; its overflow flag stays set.
- `marks_next(list, page, fates)` says for a new round of the mockup which parts are still there. `fates` has room for 32.

## The two ways to a part

**Live page.** The press names the part. The caller gives it as `parts.rows[0]`, the part around it as `rows[1]`, and so on.

**Picture.** `marks_find` fills `parts`. The innermost part is the smallest box at the place; of equal boxes it is the later one, so the list
has the outer part first. The parts around it are the boxes that hold it whole, each the smallest around the one before.

- **A press on the word in a button names the word** (`pay_label`); the button is the next part around it.
- When no box lies at the place, the nearest one is named and `beside` is set. As near: the smaller one, then the later one.
- A box of width or height 0 is passed over. False, and no parts, when no box is left or a limit is broken.
- Place 0 is the first pixel and place 1,000 the last one.

## The line

`2. checkout / pay (Button "Pay now"), 390 px wide, 40 across 82 down: the person wrote "too small"`

Beside: `2. checkout / beside pay (...)`. No part: `2. checkout / no part named, ...`. The place is in hundredths, rounded down; the mark
keeps thousandths. The line does not name the variant: the caller hands an agent the marks of the variant it repairs.

The label and the words of the person stand in quotes and cannot end them:

| In the text | In the line |
|---|---|
| `"` `\` line feed, carriage return, tab | `\"` `\\` `\n` `\r` `\t` |
| other bytes below 0x20, and 0x7F | `\u00` and two hex digits |
| a broken byte, a character that does not show or turns the reading direction | U+FFFD |
| all others, emoji too | as they are |

A label of more than 80 bytes is cut before the character that would pass them, and `...` follows.

## Refusals, in the order of the checks

| Answer | When |
|---|---|
| `MARKS_BAD_PAGE` | the variant is not 1 to 3, or the name of the screen is not sound |
| `MARKS_BAD_WIDTH` | the width is not 1 to 65,536 |
| `MARKS_BAD_PLACE` | a place above 1,000 |
| `MARKS_BAD_PART` | more than 8 parts, or a name or a kind that is not sound; a kind may be empty |
| `MARKS_BAD_TEXT` | no text, only white space, or more than 2,000 bytes |
| `MARKS_OTHER_PAGE` | another screen or variant than the first mark of the list |
| `MARKS_FULL` | 32 marks, or no number is left |

A sound name has 1 to 64 bytes from `!` to `~`, without `"` and `\`. So it has no spaces and cannot leave its place in the line.
Numbers begin at 1; each mark gets the number of the last one plus 1.

## The next round

`MARKS_PLACE_ONLY`: the mark names no part. `MARKS_STILL_THERE`: a part of that name exists. `MARKS_GONE`: `rows[0]` has gone and
`rows[around]` is the nearest part around it that is still there; `around` is the number of parts when none is. Only names are compared: a
part with a new name has gone, also when it looks the same. The result is the number of marks whose part has gone.

## Limits

32 marks, 8 parts (the innermost ones), 512 boxes. A picture and a box have sides of at most 65,536 pixels, and a box begins at most that far
from the corner. A line has at most 12,760 bytes, and its room needs one more. `marks_list` has 14,344 bytes: keep it off the stack.
Not here: storing, drawing, and whether a remark was answered.
