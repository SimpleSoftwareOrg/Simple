# sets.book

The picture book of the system `pictures` (subsystem `sets`): which pictures a night, a week or a month has, who gave the OK, and what an Undo takes
back. It only folds. It has no handler, emits nothing, reads no clock and holds no picture file, only the hashes of files.

| Selector | Bytes | Folds |
|---|---|---|
| `sets.book` | 663,072 | `sets.attached`, `sets.ok_given`, `sets.ok_taken_back`, `sets.note_set`, `sets.size_waived`, `calendar.event_set` |

`picture_book_state` is the one selector.

| Part | Count | Bytes each | Bytes |
|---|---:|---:|---:|
| sets (a subject with 8 places, one per size) | 192 | 2,984 | 572,928 |
| notes | 64 | 1,136 | 72,704 |
| ends of events | 512 | 32 | 16,384 |
| OK actions | 32 | 32 | 1,024 |
| the last OK number and seven counts | 1 | 32 | 32 |

## The folds

"Now" is the time in the head of the entry. The order of the log decides, so a replay gives the same bytes.

- **attached**: the file becomes the current picture of its size. If its hash is another one, the old picture becomes the earlier one with the time it
  left, and the note of the set is cleared. The same hash again only renews the current record (who, when, inputs, small file).
- **ok_given**: every named size whose current picture has the named hash gets the OK. The OK before it is kept behind it. A size that has another
  picture by now, or none, is left alone and counted in `stale_sizes`. An OK never makes a set.
- **ok_taken_back**: one Undo takes back the OK with this number from every set it was given to. The OK before it stands again. An OK that was taken back
  while a newer one stood never returns. An unknown number, or one taken back already, is counted in `undo_refused`.
- **note_set**: keeps the text; an empty text removes it.
- **size_waived**: 1 marks a size as not needed, 0 as wanted again. The mark stays when a file is attached. A set without a picture, mark or note is freed.
- **event_set**: when the night ends. The newest head time wins, and of two equal ones the later entry.

`calendar.event_removed` is not folded. It would change nothing: a removed night is over only when its known end has passed.

## Entries that are not valid

A stored entry is checked for its layout only, so the fold checks every value itself. A bad entry changes nothing and is counted in `malformed`: an unknown
subject kind or size, a night without an id, a week or month with a brand outside 1 to 8, bytes 5 to 15 not zero or a day outside 2000 to 2099, a zero
hash, a length out of bounds, a person 0 where a person acts, an own file with inputs, a made file without, a wrong tail. One bad set spoils its whole OK.
The numbers of OKs follow each other without a gap: an OK that does not have `picture_book_next_number` is malformed.

## Who leaves when a table is full

A set is over when its end is not after now. A night ends when the calendar says so. A week ends after seven days, a month with the first day of the next one.
Weeks and months count as over one full UTC day later, so the offset of the local time does not matter. A night whose event is unknown counts as upcoming.

- **sets**: the over set with the earliest end leaves, with its note. An upcoming set never leaves. When none is over, the new set is not kept and counted
  in `sets_refused`. `picture_book_has_room` lets the module that decides refuse before that, in words.
- **notes**: the note of the over set with the earliest end leaves. When none is over, the new note is counted in `notes_refused`.
- **ends**: the over event with the earliest end leaves. An upcoming event that finds no room is counted in `ends_refused`; its set counts as upcoming.
- **places**: a ninth size of one set is counted in `places_refused`.
- **actions**: the oldest of 32 leaves. Its OK stands, but can no longer be taken back.

A year has about 312 nights; 512 ends hold them all. 192 sets hold the nights that already have pictures, and the weeks and months.

## States

`picture_book_picture_state` gives the first that holds: making, problem (the caller's reason, or a note), none, changed, OK, new. Changed means: the OK was
given to this picture with other facts, or a made picture was made from other inputs than wanted now. The inputs of an own file are never compared.
Zero wanted inputs are not compared either. `picture_book_set_state` gives the worst of the wanted sizes, from good to bad: OK, making, new, changed, none,
problem. A size that is not needed is left out. With no size left, the set has none.

## Other questions

- `picture_book_may_ok`: may this record be sent, or has a size another picture (it names the size), or have the facts changed.
- `picture_book_undo_state` and `picture_book_undo_next`: is the action still open, and which sets would the Undo change. Start with NULL. The page names
  these sets before the person taps.
- `picture_book_knows`: does the book name this file (current, earlier, or with a standing OK or the one before; picture or small file).
- `picture_book_wants`: must the file be kept. As `knows`, but an earlier picture only for 90 days after it left.

The book keeps the hash of the facts of an OK, not the facts. The old start, name and line-up are kept by `pictures.nights`, found by the same hash.

## Tests

`picture_book_wiring_test` (every kind through the engine, a refold, the sizes), `picture_book_folds_test`, `picture_book_oks_test` (one OK over 64 sets of 8
sizes, the 33rd action), `picture_book_looks_test`, `picture_book_malformed_test`, `picture_book_room_test` (each limit and one more, the moment of the end,
the outermost times), `picture_book_year_test` (312 nights with weeks and months; a night a year ahead), `picture_book_model_fuzz` (against a second, plain
model), `picture_book_bytes_fuzz` (any bytes into every fold).
