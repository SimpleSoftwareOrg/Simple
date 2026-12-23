# posting.editorial draft_form

Pure helper that writes the finished draft of one route: the text, the pictures and the source hash, from an event's
facts and the route's form. It holds no state, does no I/O and reads no clock. One call does all of it, with and
without a form:

- `draft_form_build(request, room, out)` writes the text into `room->text` and the rest into `out`.
- `draft_form_source_hash(request, out)` gives the same hash alone, for a caller that only asks whether a draft is old.

- `draft_form_used_fields(request, image_count)` gives the used fields alone, after the parts that do not fit have gone.
- `draft_form_text_min(form)` is the smallest text limit a form may have: 80 units, or 167 with a second language. That holds
  the longest date line (23), a line end and the longest name (56), twice with the line between the languages (7).

The calls ending in `_for` take a `draft_form_aim` instead: the event, `posting.content`, the channel and the language, plus a
route, form, time zone or channel description that was just heard and is not stored yet. They look up the form of the event's route, the time
zone, the channel's description and whether the route makes stories. `draft_form_check_for` only says whether a draft can
be written.

`request->event` is the view that `draft_text` reads, with the cut mask of the whole event: the helper picks the bits
of each language. `room` is the caller's scratch space and is not state.

## Without a form

`form` is `NULL`, or `enabled` is 0: text, pictures, hash and used fields are those of `draft_text`, byte for byte.

## With a form

| part | text |
|---|---|
| date, `short` | `8.11 \| 18:00`, before the title |
| date, `long` | `Sun, 08 Nov 2026, 18:00`, after the title |
| title | the name on one line, not rewritten |
| short text | each sentence on its own line |
| full text | as written |
| line-up | `Lineup: ` / `Артисти: ` and the names |
| dress code | `Dress code: ` / `Дрескод: `; "none" and its like become `No dress code` / `Без дрескод` |
| prices | `Tickets: ` / `Билети: ` and the rows; a row with a negative price is left out |
| link | `Details: ` / `Подробности: `; not part of the form, written when the caller gives an `https://` address |

Date and title stand on two lines, and an empty line stands between all other parts. A part without a fact leaves
nothing behind. Long dashes in the short text, the full text and the dress code become `-`. The time is the venue's
local time; the end of an event is not written. With a second language, the block in the route's language comes
first, then a line `---`, then the other block. The helper knows Bulgarian words, and English ones for every other language.

## Length

The limit is the smaller of the form's and the channel's; the channel's is that of a caption when the draft has a
picture. A draft is never longer than 8,192 bytes. `channel->service` says how letters count: UTF-16 units for the
bot service and for an unknown one, code points for services 2 to 5, as their packages under `channels/` count.

A draft never has more pictures than the form's number, nor more than the channel sends in one post
(`posting_approval_pictures_max`): one in a story and on most channels.

A text that is too long loses whole parts, in both languages, until it fits: prices, full text, dress code, line-up,
link, short text. Date and title are never dropped and no part is cut. `out->dropped_parts` names what went.

## Answers

| status | meaning |
|---|---|
| `READY` | the draft can be written; the text may be empty when the form chose no part |
| `NO_TIME` | there is no zone rule, or the form wants a date and the start is not usable: wait |
| `TOO_LONG` | date and title do not fit, or every chosen part had to go: a person must look |
| `BAD_REQUEST` | a missing pointer, or a form, language or address that is not valid |

`used_fields` names the fields whose words are in the text, so that a cut field blocks an approval only where it is used.

The source hash with a form covers the event's facts in each language used, the form without its route number (two
routes can share a post), the local start time, the link and the channel's limits.

## Layout

- `src/draft_form_build.c`: the request, the limit, dropping parts.
- `src/draft_form_page.c`: the order and the parts of a block.
- `src/draft_form_words.c`: the words of each language and the date line.
- `src/draft_form_writer.c`: bounded writing, cleaning and counting.
- `src/draft_form_pick.c`: languages, pictures and used fields.
- `src/draft_form_place.c`: the lookup of form, time zone, channel and story.
- `src/draft_form_hash.c`, `src/draft_form_today.c`: the source hash, and the draft without a form.
- `tests/`: expected texts written out for each form, limits per channel, the clock change, and a fuzz target.
