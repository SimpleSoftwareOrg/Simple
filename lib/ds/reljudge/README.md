# lib/ds/reljudge

Two versions answered the same question. `reljudge_judge` compares what they sent and says `SAME`, `WANTED` or `WRONG`. Pure:
no state, no memory of its own, nothing of `lib/rt` or `lib/fmt`. The caller makes the tables from its catalogs and the rows
from the declaration of the new version.

**R3: a difference outside the declaration is wrong, however small.** A difference that no table explains is wrong too.

## What is compared

The payloads, in the order in which each version sent them. The first record of a kind belongs to the first one of this kind on
the other side, the second to the second. The heads are not handed in: sequence number, cause and version number may differ, and
the time is that of the question.

A `reljudge_kind` holds the fields of one kind. They must cover every byte, in order, padding too (`RELJUDGE_BYTES`).

| Tail | How it counts | Its field number |
|---|---|---|
| `NO_TAIL` | the record ends after `fixed_bytes` | - |
| `TEXT_TAIL` | as a whole; fields of the sort `PART` (lengths of its parts) belong to it | `fixed_fields` |
| `LIST_TAIL` | item by item, field by field | `fixed_fields` and up: the fields of one item, with offsets in the item |

Numbers have 1, 2, 4 or 8 bytes, smallest byte first. An array of numbers is `BYTES`, or one field for each number.

## The declaration

| Row | Allows |
|---|---|
| `CHANGE`, `UNITS` | new minus old is from `low` to `high`, exactly |
| `CHANGE`, `SHARE` | the same in parts of 10,000 of the number at `base`. Each edge is cut to a whole number, then one unit more is allowed, because both versions round |
| `CHANGE`, `ANY` | everything, but only for text |
| `NEW` | the new version sends a kind that the old one does not send in this step |
| `OLD_CANNOT_READ` | the old version lacks this kind (`old_reads` is false), and that is accepted. It needs `NEW` beside it |

- Up to 3 conditions narrow a change. A condition and `base` read a number of the old version's record, or of the question when
  its kind is the named one. For a field of a list they may also name a field of the same item.
- One row that allows the difference is enough. Rows after the 64th are not looked at. A row that makes no sense (a range the
  wrong way round, `ANY` for a number, a place that is not there) allows nothing.
- No row allows a kind that is missing, one more or one less of a kind that both send, another order, or a longer or shorter
  list.

## The answer

`first` is the first wrong difference, or the first wanted one when nothing is wrong.

| Reason | `before` and `after` |
|---|---|
| `VALUE` | both numbers, a signed one extended to 64 bits; for text and bytes the first byte that differs, at `offset` |
| `LENGTH` | bytes of the tail |
| `ADDED`, `MISSING`, `ORDER` | how many records of this kind each side has |
| `UNREAD` | the same; the old version cannot read this |
| `MISFIT` | lengths of two records that differ and do not fit their table, or have none |

`due` and `shown` have one bit for each row, and are 0 after `WRONG`.

- `shown`: this row allowed a difference.
- `due`: this row applied, and the old value would be outside of its range and of that of every other row that applied to the
  same field. So a difference had to show. One row that allows no change keeps the others for this field from being due.

For the guard, `WRONG` is `OUTSIDE`, `WANTED` is `CHANGED`, `SAME` with `due` is `UNCHANGED`, `SAME` without it is `SAME`.
**With this the guard finds a missing change only when no declared change shows.** It stops at the 20th `UNCHANGED`, but after
one `CHANGED`, from any row, it never says `MISSING`. To find the others the caller collects `due` and `shown` with `|` over all
answers of the release, also the `WANTED` ones. A row in `due & ~shown` had to show and never did. Where several rows applied to
one field, one that shows is enough.

Never due are a text, a new kind, a small price whose range holds 0, and a row beside one that allows no change. So nobody hears
when such a change never comes.

## The limit

**A wrong cent inside a wanted range is hardly ever seen.** `reljudge_trial_test` repeats the 5,000 invented orders of a trial:
the fee may rise by 0.40% to 0.55% of the price in one country, and there the new version is wrong by one cent. 16 of 1,061 wrong
fees are found, the first at order 998. In a country without a declared change all 992 are found, the first at order 3. Narrow
ranges and written examples help; this module cannot.

## Tests

`range`: edges, conditions, large numbers. `kinds`: new, missing, order, and a change that is due beside one that shows. `tail`:
text and lists. `table`: gaps, padding and rows that make no sense. `reljudge_fuzz`: a step compared with itself is the same;
both orders of the sides find a difference or none, as a plain comparison of the bytes does; ranges against a second computation
without division.
