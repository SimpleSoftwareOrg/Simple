# lib/ds/itemup

When a part cannot be built as designed, the level above thinks again and all other parts go on. This package says what
happens to which item. Pure: it reads the tree of `itembook` and two trees of `designfit`, changes neither, has no clock and
keeps nothing. The answer (about 2.4 KB) belongs to the caller.

| Call | When |
|---|---|
| `itemup_raised` | an item has a problem |
| `itemup_redesigned` | the level that had to think again has a new design |

The caller keeps the `itemup_trouble` of the last answer and gives it to the next call: the item that had the problem first,
the level that thinks now, the problem, its proof, and how often it went up. `itemup_raised` reads no `level`. When the same
item has a problem again later, the caller goes on with the old `ups`.

| Word | Meaning |
|---|---|
| `NO_SUCH_ITEM`, `ITEM_CLOSED`, `UNKNOWN_PROBLEM`, `NOT_ABOVE`, `WRONG_DESIGN` | refused, nothing happens. `NOT_ABOVE`: the level does not stand above the item. `WRONG_DESIGN`: a list or a tree of designs names nothing, an item has two places, or the level or one above it is no longer in the design |
| `ORDINARY_FAULT` | no proof (R7): an ordinary fault of the work, nothing stops |
| `GOES_UP` | the level in the answer designs again |
| `COMES_DOWN` | the new design helps a level between, and that level designs again |
| `SETTLED` | the new design changes something for the item |
| `ASKS` | a question to the person about the level in the answer: it is the root, or the item went up 3 times already |

| Act | Meaning |
|---|---|
| `PAUSES` | nothing new starts there |
| `DESIGNS_AGAIN` | back to the design; the stage table of the item says which stage that is |
| `GOES_ON` | the pause is over |
| `CHECKS_AGAIN` | back to the check of its design, also when it paused |
| `GETS_REPAIR` | it is finished and stays closed; a repair item takes the change |
| `IS_GONE` | open, but its part or one above it is no longer in the design; the caller closes it |

An item that is not named goes on as before.

## Rules

- **Proof** is the hash of a paper with a measurement, or the number of an example that fails. It is not opened here.
- **Only its own branch stops:** the item, all that is open below it, and on the way up the levels that have thought already.
  Brothers go on.
- **What helps the item:** other events, a changed agreed thing or a part that is gone, at the item or below it. A new limit
  or a folder is no event: for that the caller sets `other_change`.
- **When nothing helps,** it goes up one more level with the same proof. The design that did not help is not used: nobody is
  told about it and no person is asked. The next `before` is still the design the parts were built by.
- **When it helps only a level between,** that level designs again, and the item stays paused. This is no new time up.
- **Other events** come from `designfit_changed`. The caller says in `places` which item is which part of the design; an item
  without a place has no events of its own. All items of the tree are looked at, not only the brothers. The level that made
  the new design is not sent to the check here, because its own stage leads there.
- **Finished** is closed as done, approved or done already. What was dropped, replaced or a double gets nothing. A part with
  several items gets one repair, and none when an open item of the same part is checked again. An open item that is gone
  takes no repair away.
- **What a person agreed to (R8)**, an example, a rule or a mockup, is changed when its two hashes differ. `questions` gives
  its places in the list, whatever level made the change. `rests` says which parts rest on it: they have
  `waits_for_person`, and the act comes after the yes. The caller names a part only when its own design uses the thing.
  Person 0 means that nobody agreed: the part is checked again without a question.
- **Two problems at once** are two troubles. Each answer is about its own; an item goes on when no trouble holds it.
- **There is always a way on:** each answer leaves an open item that goes on, or an open question.

Limits: 65 items in a tree, 64 agreed things, 1,024 lines in `rests`.

## Tests

| Test | Covers |
|---|---|
| `itemup_raise_test` | proof, the own branch, the root, the fourth time |
| `itemup_design_test` | brothers, repairs, further up, down again, parts that are gone |
| `itemup_person_test` | example, rule and mockup, also changed by an upper level |
| `itemup_refuse_test` | each refusal; no byte of the book changes |
| `itemup_random_test` | 3,000 random trees of up to 64 items, each trouble followed to its end and compared with a second plain computation; always a way on or a question |
| `itemup_fuzz` | the same comparison for any bytes |
