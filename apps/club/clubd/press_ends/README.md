# press_ends: what became of a press, said in the head line of a look

A look may carry `was=NUMBER[.NUMBER...]` (checked by `lib/drv/pageserve`). Before the page is drawn, `press_ends_write` reads each
number in the press book by number and person and writes the members that `press_ends_splice` puts into the first line of the answer:

- `me`: the mark of the person, 16 hex signs, empty for the look-only login and for anybody who is not known.
- `was` (only when the look asked): for each number `number`, `outcome` (`open`, `done`, `refused`, `waits`, `unknown`), `words`, and,
  when the person may open it now, `address` and `title` of the thing.

`me` stands there when the look has `was` or a press is on for this person; otherwise the answer is byte for byte as without this package.
When the ends do not fit into the answer (`press_ends_fit`), the answer goes out with `me` alone, and without anything when that does not fit either. A number that is missing from an answer is not answered.

The mark is the first 8 bytes of SHA-256 of a label, `PAGE_AUDIENCE` and the number of the person. It only tells two people on one phone
apart. It is no secret and grants nothing: whoever knows the audience can work out the number of the person from it, so nothing may ever
trust the mark. Who somebody is comes from the login alone.

The package holds no memory between two calls: the writer, one title and one address stand on the stack, and `press_ends_splice` makes
the room for the ends inside the answer itself. The number of the post or article is read from the stored arguments piece by piece; when it
stands there twice, is longer than 72 bytes or the arguments are no whole JSON, there is no title.

## The page's side (`apps/club/clubd/page/club.js`)

Before a press is sent the page writes a note into `localStorage` under `was.NUMBER`: time, mark, address where it was pressed, never a
title. The mark is that of the page the person pressed on, not of the last answer. A press other than "I have read this" is not sent when the
note cannot be written, and a second press while the first is under way is not sent and says so. Looks carry `was` for the notes still open; a
timer asks after 5, 15, 30, 60 and 125 s, and when the tab comes back. A timed look never draws the page. A done note whose page has been
drawn after it was known leaves silently; the others, "not done" included, stand one after another until pressed. "Not known whether it was
done" comes only after a look sent more than two minutes after the press had no answer for it. When a timed look brings the mark of somebody
else, the page is drawn anew. Notes older than 30 days are removed.
The tests are `tests/club_js_press_test.mjs` and `tests/club_js_was_test.mjs`, run with node.
