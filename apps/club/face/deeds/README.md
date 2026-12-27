# deeds

What a page of the club may do (`deeds_all.h`, target `deeds`).

`club_deeds` has one row (`face_deed`, see `lib/view/face`) for each action of the club that changes something: its verb, how dangerous
it is, what a second press would do, the read with the state before, and for a grave one the warning and the word to type.

- A row without a button (`served` 0) has a whole sentence in `ask` that says how to ask Claude, with an invented example.
- 25 rows are never offered (`FACE_NOT_OFFERED`); each has its reason, which a page may show.
- `src/deeds_rest.c` holds the rows of all families whose own file does not exist yet. Whoever writes the file of a family takes its rows out of
  there, lowers `CLUB_DEEDS_REST` and adds the new part to `club_deed_parts`; nothing else changes.
- An action that is new in Front needs its row in the same change. The danger of each action, what a second press does, when it is
  finished, its form number and what raises its danger are written a second time in `tests/deeds_pinned.h`: danger may be raised in any
  change, and lowered only when the owners say so.
- `club_deeds_exact` names the actions that must send the exact ids of the thing on the page.

`deeds_all_test` compares the rows with the actions Front declares and judges them with `face_deeds_check`.
