# lib/ds/roomrule

How much room a machine really has for new jobs, when programs that nobody booked use it too. Pure, whole numbers only, no
state and no clock. It reads no figure itself and stops no running job.

## Room: `roomrule_room`

| Dimension | Room |
|---|---|
| Memory, disk space | smaller of `ceiling` and `size` - `reserve` - `others`, less what our jobs take |
| Processor, disk operations, network | `size` - `others`, less what our jobs take |

- **The ceiling is for our jobs alone.** Others use up the size, not the ceiling. So the bookings that are let in never
  pass the smaller of ceiling and size less reserve. No ceiling is `DEMAND_LARGEST`.
- **Each job counts once**, in each dimension with the larger of `booked` and `used`.
- **The use of a young job may be unknown.** Up to and including 10 s after its start it has not taken its memory yet, so it
  counts at least with its booking.
- **An unknown figure closes the machine**: all ones, or a bit in `unknown` of a claim. Then the room is 0 in all
  dimensions. This holds for size, others, limits, both pressures, every booking, and the use of every job that is not
  young. A caller that cannot measure single jobs gives the booking as the use, and so answers for it.
- `closed` is one word: `ROOMRULE_UNKNOWN`, or the first dimension without room in the order memory, disk space,
  processor, disk operations, network, or `ROOMRULE_OPEN`. The other dimensions still have their figures in `room`.
- `others` in disk space is all that no job in `jobs` holds, also what ended jobs left behind.
- A figure ends at 4 TiB, as in `demand_claim`. For a larger disk give as size what is free plus what our jobs hold, and 0
  for others.

## May this job start: `roomrule_lets`

It says only what a comparison with `room` cannot say. That the claim fits is the business of the caller, for example
with `placerule_fits`.

| Reason | The job waits when |
|---|---|
| `ROOMRULE_UNKNOWN` | a figure of the machine is unknown |
| `ROOMRULE_MEMORY_PRESSURE` | tasks waited for memory for more than 10% of the time, and the job claims 256 MiB or more |
| `ROOMRULE_DISK_PRESSURE` | the brake is closed, and the job is a heavy writer |
| `ROOMRULE_WRITERS_FULL` | `limits.writers` heavy writers run already, and the job is one too (usual: `ROOMRULE_WRITERS`, 2) |

A heavy writer is expected to write more than 1 GiB; an unknown amount counts as more. After each start ask
`roomrule_room` again, with the new job in the list.

## The brake: `roomrule_brake_next`

Pressures are per mille of the last 10 s. More than 200 for the disk closes the brake. It opens when all figures were below
100 for 30 s, counted from the first low one. A figure of 100 or more, an unknown one, or a clock that goes back behind the
first low figure starts the 30 s anew. After a smaller step back they go on from the first low figure. An unknown figure
alone does not close the brake.

The caller keeps the brake: all zero at first, then `answer.brake` of the last call. Between two calls the older figure is
taken to hold, so each new figure must be given. The same figure at the same time changes nothing.

## Tests

| Test | Covers |
|---|---|
| `roomrule_room_test` | each figure unknown, each dimension, ceiling and reserve at their edges, young jobs, memory pressure |
| `roomrule_writers_test` | number of heavy writers, the brake at its edges |
| `roomrule_days_test` | 10,000 random steps with jobs that start, grow and end, against a second plain computation; the bookings never pass the limit |
| `roomrule_fuzz` | the same second computation on any values |
