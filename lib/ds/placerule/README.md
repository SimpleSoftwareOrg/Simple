# lib/ds/placerule

Which job is next and which machine takes it, as plain functions that a simulator and a real placement can both call. Pure,
whole numbers only, no state.

## Order: `placerule_before`

Expected processor time / (1 + wait / 120 s), smallest first, then the smaller job number. It is computed by multiplying
across in 64 bits. Waiting counts up to 2^30 ms. Unknown work (all ones) counts as the largest.

`guessed` says that nothing was learnt about the work yet: `processor_ms` is only a first value for a whole class, or unknown.
Then it is not read, and the work counts as 120 s. So guessed jobs keep their order of arrival among themselves, a known job
under 120 s goes before a fresh guess, and the order stays free of cycles. The caller sets the mark; without it the figure
counts as known.

No machine is held back for an old job: a smaller job that fits goes first when the large one does not fit. So a large job
can wait long under heavy load.

## Fit: `placerule_fits`

| Reason | The job is refused when |
|---|---|
| `PLACERULE_NOT_OPEN` | the machine takes no new work |
| `PLACERULE_MEMORY` | booked + claim + the two largest bursts, the new one included, > size |
| `PLACERULE_SPACE` | booked + held by ended jobs + claim > size |
| `PLACERULE_PROCESSOR`, `PLACERULE_DISK`, `PLACERULE_NETWORK` | booked + claim > size, where a job asks at most the machine's whole size |

They are checked in this order. An ordinary job has a burst of 0, but it leaves the room for the bursts of others. So an open
machine with nothing booked takes every job whose claim and burst fit its memory and whose disk claim fits the space that is
left.

The caller keeps the books. `burst_kib` holds the two largest bursts of the sessions on the machine, in any order. The
`unknown` bits of sizes, booked amounts and claims are not read: an unknown figure is claimed as 0. `running` is the number of
running jobs, for callers that look for idle machines; no rule reads it.

## Place: `placerule_least_loaded`

Of the machines that fit, the one where this job is expected to end first:

    time = larger of (processor share after placing, 1/2) / speed

So up to half of its booked processor a machine does not slow down and only the speed counts; above it the time grows with the
share. Equal times go to the lower share, then to the lower number (the index). `speed_milli` is per mille of a reference
machine; 0 is unknown and counts as 1000. With machines of one speed the lowest share wins. The rule does not wait for a fast
machine that is full. A machine of size 0 counts as full. The comparison is exact, by multiplying across in 96 bits.

When none fits, `machine` is `PLACERULE_NO_MACHINE` and the reason is the one of the machine that came furthest in the order
above.

## Tests

| Test | Covers |
|---|---|
| `placerule_order_test` | waiting, unknown and largest work, guessed jobs beside known ones, 1,000 random jobs without a cycle or a tie |
| `placerule_fits_test` | each reason at its edge, bursts, held space, too many threads |
| `placerule_place_test` | shares, speeds, ties, reasons; the order of the machines; 10,000 random questions against a second plain computation, with one speed also against the lowest share alone |
| `placerule_fuzz` | the same second computations on any values; three jobs never form a cycle; the figure of a guess is not read |
