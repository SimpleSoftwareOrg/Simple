# lib/ds/levelrule

Which of two waiting jobs goes first when there is not room for both. Pure, whole numbers only, no state and no clock.

`levelrule_before(left, right, own)` compares four things, in this order:

| | Compared | Rule |
|---|---|---|
| 1 | `level` | now, high, usual, later. Each full 4 hours of `wait_ms` lift a job by one level, up to high and never to now |
| 2 | `place` | the place in the queue a person gave: 1 before 2, and 0 (none) after all given places |
| 3 | `own` | the caller's order, a function that gets its `context` and the two job numbers |
| 4 | `number` | the smaller number, when the caller's order says nothing or contradicts itself |

- **A total order.** Of two jobs with different numbers one is always first, and the order never goes in a circle. For
  that the numbers must be unique, and the caller's order must be a ranking: each job has one rank, the lower rank goes
  first, and it says nothing only about equal ranks. An order by one figure per job is a ranking, and so is a total order.
  One that says only "2 before 0" is not: 2, 0, 1 and 2 again is a circle.
- `own` and `own->before` must not be NULL. `context` may be.
- **A lifted job is a full member of its new level.** Its place counts there.
- **Nobody waits for ever, with two limits.** After 8 hours every job is at least high. Inside high the places of a person
  and the caller's order decide: an order that counts waiting, such as `placerule_before`, gives an old job its turn. A
  person who always gives new places, or new jobs of level now without end, can still hold it back.
- **An unknown level counts as usual**, also the 0 of a field nobody filled in.
- **It only orders.** It never says "stop here": when the first job does not fit, the caller goes on with the next one.
- `wait_ms` ends at 49 days. The caller stops there and does not wrap around.

`tests/levelrule_test.c` covers each rule at its edge and 100,000 random triples. `tests/levelrule_fuzz.c` compares the
answer with a second plain computation.
