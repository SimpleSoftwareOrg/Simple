# lib/ds/billbook: the bills of one till as a book of steps

Which bills are open, what stands on them, and what became of each payment. The state is a fold over steps: the same steps give
the same bytes again. Pure: no clock (the step carries the time), no files, no words for the page. The caller owns the state (one
`billbook`, 304,264 bytes); all zero is the empty book. One book is one till. Money is worked out by `lib/view/billsum`.

`billbook_apply` enters one step and answers with a `billbook_answer`, the number of the bill and the place of the line.

| Step | Fields | Effect |
|---|---|---|
| 1 open | - | a new bill; numbers run on from 1 and never start again |
| 2 line | product, line | one more line at the end; a free drink has a reason and no price |
| 3 take back | line index, pieces, choice = why | the pieces no longer count; the line stays with who, when and why |
| 4 tip | cents | replaces the tip; 0 is no tip |
| 5 pay | choice = card, cash or nothing, version seen, sum shown, money given | locks the bill and begins an attempt |
| 6 closed | attempt, sum, print time, receipt, fiscal device | the till's word that it has printed |
| 7 trouble | attempt, choice = not sent, refused or unknown | the till's word that it has not, or no word at all |
| 8 booked | - | the finished receipt was read elsewhere; the printed bill leaves the book |

**A press counts once.** Steps 1 to 5 come from a device and carry its number, the number of the press and a person. A number that
came before changes no byte, whatever its first answer was: a refused payment is never carried out by its own repeat. A press may
be overtaken by up to 63 later ones of its device; an older one is refused as old, not counted. The book remembers 32 devices. A
33rd takes the place of the one that was quiet longest, if that is more than 12 hours; else it is refused.

**Paid means printed.** Only a print time together with receipt number and fiscal device ends a bill and moves the sums.

| State | Meaning | Leaves by |
|---|---|---|
| filling | lines, tip and payment are possible | pay |
| closing | with the till; nothing on the bill can change | closed, trouble |
| not known | no word from the till | closed, or a clear "not sent" or "refused" |
| no number | a print time without receipt number or device | closed with both |
| disputed | the till's words do not agree | a person; no step for it yet |

- **A second attempt** needs a clear end of the first. A bill has 99 attempts; `billbook_reference` makes the number for the till.
- **A dispute** is: another sum than ours, a receipt after a refusal or for an older attempt, a refusal after a print time, a
  receipt that another bill has. Nothing is added to the sums.
- **A second receipt** for one bill sets `stopped_by`: no payment at all until the caller sets it back to 0.
- **Two unclear bills** (not known, no number, disputed) stop payments until one is cleared.
- **A receipt from before the press** does not count. The till's clock may be up to 60 seconds behind ours.
- **After a first payment** a line goes back only with a reason, and it is marked as not yet seen by another person.
- **Within 120 seconds** a line goes back without a reason.
- **`moment`** says when the sale is opened at the till. While it is unset (0) no payment is taken. The caller sets it.
- **A bill of free drinks only** ends with the way "nothing" and never meets the till. A bill with a sum cannot end that way.

**Limits:** 96 bills not yet printed, 1,024 bills in all with those printed and not booked, 64 lines a bill (lines taken back count),
the last bill number 21,474,835, times from 1970 to the year 9999. When the book is full a new bill is refused; nothing is pushed out.

**The sums** hold turnover, discount, tips and payments by way, and pieces sold and given by reason, of all bills that ended. What was
paid by card and by cash is always the turnover and the tips together.
