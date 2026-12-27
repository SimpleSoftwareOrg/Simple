# press_ends: what became of a press, said in the head line of a look

A look may carry `was=NUMBER[.NUMBER...]` (checked by `lib/drv/pageserve`). Before the page is drawn, `press_ends_write` reads each
number in the press book by number and person and writes the members that `press_ends_splice` puts into the first line of the answer:

- `me`: the mark of the person, 16 hex signs, empty for the look-only login and for anybody who is not known.
- `was` (only when the look asked): for each number `number`, `outcome` (`open`, `done`, `refused`, `waits`, `unknown`), `words`, and,
  when the person may open it now, `address` and `title` of the thing.

`me` stands there when the look has `was` or a press is on for this person; otherwise the answer is byte for byte as without this package.
When the ends do not fit into the answer, the answer goes out without them. A number that is missing from an answer is not answered.

The mark is the first 8 bytes of SHA-256 of a label, `PAGE_AUDIENCE` and the number of the person. It only tells two people on one phone
apart. It is no secret and grants nothing: whoever knows the audience can work out the number of the person from it, so nothing may ever
trust the mark. Who somebody is comes from the login alone.
