# pictures.sets catalog

The catalog of the `sets` subsystem of `pictures` (scope 1, kinds from 4,096): what a person or the painter did to the pictures of a night, a
week or a month. `sets.book` folds them; no module emits them yet. No byte of a picture is ever in an event, only its SHA-256 and
its size in bytes.

| Index | Kind | Entry | Fixed part | Tail (most) | Who sends it |
|---|---|---|---|---|---|
| 0 | `SETS_ATTACHED` 4096 | `sets.attached` | 128 | none | the deciding module when a person brings in a file; later the painter's result too |
| 1 | `SETS_OK_GIVEN` 4097 | `sets.ok_given` | 16 | 1 to 64 records of 320: 20,480 | the deciding module when an approver gives the OK, one event for one tap |
| 2 | `SETS_OK_TAKEN_BACK` 4098 | `sets.ok_taken_back` | 8 | none | the deciding module when an approver undoes one OK |
| 3 | `SETS_NOTE_SET` 4099 | `sets.note_set` | 24 | the note, UTF-8: 1,120 | the deciding module when an editor asks for a new file or takes the note back |
| 4 | `SETS_SIZE_WAIVED` 4100 | `sets.size_waived` | 24 | none | the deciding module when an editor goes on without a size, or wants it again |
| 5 | `SETS_CLOCK_TICK` 4101 | `clock.tick` | library | library | the clock driver |
| 6 | `SETS_CLOCK_WAKE` 4102 | `clock.wake` | library | library | a module that wants a tick |
| 7 | `SETS_PAGE_ASKED` 4103 | `page.asked` | library | library | the page driver, for every action of a signed-in person |
| 8 | `SETS_PAGE_ANSWERED` 4104 | `page.answered` | library | library | the deciding module, once for every `page.asked` |

Libraries: `clock`, `page`. Every own entry is consumed. `sets.ok_given` and `sets.ok_taken_back` are external: the shared module
`pictures.nights` and the subsystem that publishes read them too. The other three are internal. The border is not part of an entry's hash
or of the lock.

The largest `sets.ok_given` is 20,496 bytes, 20,528 with the event head; the largest `page.asked` is 49,463 with it. An event may have 65,536.
The time of an event is the time in its head.

## Fields

`subject` with `subject_kind` says what a set is about, see below. `person` is a directory person. `reserved` is zero.

### sets.attached

A picture becomes the current one of its subject and size. Bringing in another file is the same entry again: that is how a picture is replaced.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `subject` | u8[16] | the subject |
| 16 | `inputs` | u8[32] | made here: SHA-256 of everything it was made from; own file: all zero |
| 48 | `hash` | u8[32] | SHA-256 of the picture |
| 80 | `small` | u8[32] | SHA-256 of the small picture |
| 112 | `person` | u32 | who brought it in; 0: made here without a person |
| 116 | `bytes` | u32, 1..1,000,000 | length of the picture |
| 120 | `small_bytes` | u32, 1..40,000 | length of the small picture |
| 124 | `subject_kind` | u8, 1..3 | the kind of subject |
| 125 | `size` | u8, 1..10 | the size |
| 126 | `source` | u8, 1..2 | 1 own file, 2 made here |
| 127 | `reserved` | u8 | zero |

### sets.ok_given

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `number` | u32, 1.. | the number of this OK; an Undo names it and takes back all its sets |
| 4 | `person` | u32, 1.. | who gave it |
| 8 | `set_count` | u8, 1..64 | the number of records |
| 9 | `reserved` | u8[7] | zero |

Each record (`sets_ok_record`, 320 bytes) is one set as the person saw it:

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `subject` | u8[16] | the subject |
| 16 | `facts` | u8[32] | SHA-256 of the facts that were shown beside the pictures |
| 48 | `hashes` | u8[256] | eight places of 32 bytes: place n is the picture of `sizes[n]`; unused places are zero |
| 304 | `subject_kind` | u8, 1..3 | the kind of subject |
| 305 | `size_count` | u8, 1..8 | the places used, from the first |
| 306 | `sizes` | u8[8], each 0..10 | the size of each place; 0 in unused places |
| 314 | `reserved` | u8[6] | zero |

### sets.ok_taken_back

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `number` | u32, 1.. | the OK that ends |
| 4 | `person` | u32, 1.. | who took it back |

### sets.note_set

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `subject` | u8[16] | the subject |
| 16 | `person` | u32, 1.. | who wrote it |
| 20 | `text_bytes` | u16, 0..1,120 | tail part: what to change; 0 takes the note back |
| 22 | `subject_kind` | u8, 1..3 | the kind of subject |
| 23 | `reserved` | u8 | zero |

### sets.size_waived

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `subject` | u8[16] | the subject |
| 16 | `person` | u32, 1.. | who decided it |
| 20 | `subject_kind` | u8, 1..3 | the kind of subject |
| 21 | `size` | u8, 1..10 | the size |
| 22 | `waived` | u8, 0..1 | 1 go on without this size, 0 it is wanted again |
| 23 | `reserved` | u8 | zero |

## Subjects

| `subject_kind` | Name | The 16 bytes of `subject` |
|---|---|---|
| 1 | `SETS_SUBJECT_NIGHT` | the id of the calendar event, as it is |
| 2 | `SETS_SUBJECT_WEEK` | bytes 0 to 3 the first local day, u32 little-endian; byte 4 the brand, 1..8; bytes 5 to 15 zero |
| 3 | `SETS_SUBJECT_MONTH` | the same |

A week and a month that start on the same day have the same 16 bytes. **Every key and every comparison uses `subject_kind` and `subject` together.**

**Local day** is the venue's calendar day, counted in days since 1970-01-01. It is taken from the event's local date (`eutime_local_day`), never
from UTC. Example: in a place two hours ahead of UTC a night starts on Friday 1 January 2027 at 00:30. In UTC that is still 31 December, 22:30. Its
local day is 20,819, 1 January, so it belongs to the month that starts on 20,819 and not to December. The rule that a club night runs from noon to
noon (`eutime_night`) is not used here either.

`sets_subject.h` (target `:subject`) is the only place that lays out or reads the bytes of a week or a month:

- `sets_subject_build(kind, span, subject)` writes the bytes of a first day and a brand;
- `sets_subject_read(kind, subject, span)` gives them back.

Both return false, and write nothing, for a kind other than week and month, a brand outside 1..8 and a missing pointer; reading also for a byte 5 to 15
that is not zero. Any first day is taken: they do not judge on which weekday a week starts or whether a month starts on its first day. The catalog's own check
sees `subject` as plain bytes, so a module that takes a subject from outside reads it with `sets_subject_read` before it writes an event.

## Sizes

`sets_sizes[size - 1]` is the row of a size.

| Size | Name | Pixels | Name on the website |
|---|---|---|---|
| 1 | `SETS_SIZE_LANDSCAPE` | 2778x1561 | `landscape-text` |
| 2 | `SETS_SIZE_LANDSCAPE_CLEAN` | 2778x1561 | `notext` |
| 3 | `SETS_SIZE_PORTRAIT` | 1080x1350 | `portrait` |
| 4 | `SETS_SIZE_SQUARE` | 1080x1080 | `square` |
| 5 | `SETS_SIZE_GOOGLE` | 1200x900 | `google` |
| 6 | `SETS_SIZE_STORY` | 1080x1920 | `story` |
| 7 | `SETS_SIZE_BANNER` | 640x960 | `banner` |
| 8 | `SETS_SIZE_BANNER_WIDE` | 640x100 | `banner-wide` |
| 9 | `SETS_SIZE_TALL` | 1080x1920 | none, an empty text |
| 10 | `SETS_SIZE_COVER` | 1640x720 | none, an empty text |

Story and tall have the same pixels: for a night it is story, for a month tall.

## What the catalog does not check

A bound sees one field. That an own file has zero `inputs` and a person, that the used places of an OK have a size and no size twice, that the note is
UTF-8 and that a person has the right are the deciding module's work, before it writes the event. A module that folds these entries still treats
them as any stored value.

The lock is produced by `python3 -I -B tools/evlock.py write systems/pictures/sets/catalog`.

## Tests

`sets_lock_test` (the lock against the catalog), `sets_rows_test` (order, kinds, every offset, size and bound by value), `sets_payload_test` (every bound at
its edge and one past it, exact lengths, the largest payloads), `sets_sizes_test` (the size table and the codes by value), `sets_subject_test` (the bytes of a
subject, pinned, and every refusal), `sets_subject_fuzz` (random bytes: read and build agree).
