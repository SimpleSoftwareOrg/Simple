# lib/ds/verbook

Which version of a program may run on this machine, what waits, what is barred, and what it goes back to. One `verbook` for
each app or system. Pure: the caller gives the time, checks who the sender is and whether the file is here and whole, starts
programs and stores the text. The caller owns the memory (15,392 bytes); all zero is an empty table. A call that is refused
changes no byte.

## The rows

| State | Meaning | File |
|---|---|---|
| waiting | ordered, not started. At most one: a newer order replaces it | kept |
| current | runs | kept |
| earlier | ran before; one can go back to it | kept |
| taken back | ran, and was left by a going back | kept |
| remembered | taken back, and no longer one of the last five. Only its digest stays, until the hold is lifted | may go |
| barred | never runs here again | may go |

**The last five** are the rows earlier and taken back together. When a sixth joins, the oldest one that was taken back goes;
only when there is none, the oldest earlier one. So bad versions never push the good one out. `verbook_may_delete` is false
for every file that is kept. It is true for a file whose order has not come yet, so the caller spares files that just arrived.

## The calls

| Call | What it does | Refused when |
|---|---|---|
| `verbook_take_order` | the version waits | sender not in the list, order number not above the last one, file missing or damaged, barred, current, held, frozen, quiet time, no such time, *in spite of* incomplete, table full |
| `verbook_make_current` | the waiting version is current, the one before is earlier | nothing waits, held, frozen, quiet time, no such time |
| `verbook_go_back` | to the one before (`NULL`), or to a named earlier one; sets the hold | nothing before, not kept, taken back already, barred, current |
| `verbook_lift_hold` | a person ends the hold | no person, no hold |
| `verbook_bar` | the digest never comes in again, also one that was never here. The current one is left first, as by `verbook_go_back` | barred already, current with no earlier one, table full |
| `verbook_freeze`, `verbook_thaw` | nothing new comes in, for a person, the factory or an unsteady safety test. Each ends on its own | no person (only for the freeze of a person), no such freezer, it is so already |

## Rules

- **Going back** takes back every version that is newer than the target. So going back again always reaches an older one and
  never goes in circles. A version that was taken back comes in again only by a new order after the hold was lifted.
- **The hold** (R10) keeps out: versions that were taken back, the version that waited, and every order given up to the second
  of the going back, by the clock of the sender (`ordered_s`). A later order with another digest comes in; the hold stays.
  Without a time of that going back (see below) nobody knows what was ordered before, so every order is held until the lift.
  A later going back holds all versions again that are still in the table as taken back.
- **After the lift** a version that still waits may start.
- **A freeze** (R12) stops orders and the start of a waiting version. It never stops what runs, a going back or a bar.
- **Quiet times** are configuration in `verbook_setup`, in the local time of a place with the summer time of the EU: weekly
  (bit 0 is Monday; an end that is not after the beginning is on the next day) or from one date to another. The end is the
  first minute that is no longer quiet.
- ***In spite of*** passes a quiet time, not a freeze, a hold or a bar. It needs a person and a reason of 1 to 59 bytes
  without control characters; both stay in the row.
- **A time** outside of 2 January 2000 to 30 December 2099 lets nothing new in. Going back works also then, but holds every order
  until the lift. A wrong clock inside of these years is not noticed: when it is slow at the going back, an order given
  between its time and the real one can come in, unless its digest was taken back.
- **Full.** 128 rows. A going back, and a bar of a version in the table, always find room. Bars are never dropped, so after
  about 120 of them no new version comes in.

## Can one always go back?

After a new version started, yes: to the one that ran before it or, when that was barred, to one before that. After going
back to the oldest there is nothing before: the newer ones are kept, but they were left for a reason and need the lift and a new order.

## The text

`verbook_write` needs at most `VERBOOK_TEXT_MOST` bytes. The rows are state, digest, order number, time of arrival and, with
*in spite of*, person and reason:

```
verbook 1
last 2
hold 0 0
freeze
earlier 0100...00 1 1797336020
current 0200...00 2 1797336050
end
```

`hold` has the last order number and the time of the going back, or 18446744073709551615 when that had no time. `freeze`
lists `person`, `factory`, `unsteady-test`.

`verbook_read` takes only the spelling of `verbook_write`, and only when all of this holds:

- At most one row waits, at most one is current, at most five are earlier or taken back. Without a current one there is no
  hold, and no row is earlier, taken back or remembered.
- No order number is above `last`, and none but 0 is there twice. Only a barred row without a person has number 0. The
  waiting one has the last number, an earlier one a lower number than the current one.
- The number of a hold is not above `last` and not that of the current one. Its time is inside of the years above, or the
  largest number. A row that was taken back, remembered or barred is there from which it can come: not above the hold and,
  while the current one is older than the hold, above the current one. No row that was taken back or remembered is above
  the hold. Without a hold its time is 0 and no row is remembered.
- A digest is there twice only when one of the two waits and the other is earlier, or was taken back and the waiting one was
  not ordered after the hold.

Else it is false and the table is empty. **An empty table has no bars and no hold**, so a caller must not go on with it when a
text was there. There is no checksum: other damage is not noticed, for example the lost line of a barred version.

## Tests

`verbook_order_test`, `verbook_back_test`, `verbook_freeze_test` and `verbook_text_test` have one test for each rule.
`verbook_random_test` compares 100,000 random orders, with starts, goings back (some without a time), bars and freezes between
them, with a plain second model that deletes each file as soon as it may. `verbook_fuzz` does the same with any bytes, and reads any text.
