# lib/ds/givelist

What a run is told from earlier work, without asking. Pure: no state, no clock, no text.

- **At the start:** decisions of people for the folders of the task, for a folder above them or inside them. At most 8 records and
  6 KiB.
- **After a failed check:** failures with exactly this error key and what cured them. At most 3 records and 6 KiB.
- **Order:** the exact key first, then the newest (the larger number). A record that does not fit is left out whole, and the next
  one is tried.
- **Never given:** what is not checked, contradicted, of outside or unknown origin, or harmed more often than it helped. A decision
  that the factory's own programs wrote is no decision of a person. Lessons are never pushed. An agent can still search for all
  of them.
- **Control group:** about one run in five gets nothing, at both moments. The group follows from the run's number and a seed
  alone, so a replay gives the same, and the answer always names it. The share depends a little on the seed: over the runs 1 to
  10,000 it lay between 18.7% and 21.0% for the seeds 0 to 299. The test holds four seeds to 19% to 21%.

`number` is the record's number in the log; 0 is no record. `key` is a folder without a slash at the end for a decision, and the
error key for a cure. `size` is the bytes that would be given; a record of size 0 is not given. A record with several folders
stands in the book once for each of them, with the same number, and is given once.

The numbers of the origins (1 owner, 2 user, 3 factory, 4 foreign) and of the groups (1 gets, 2 control) are those of the
permanent events `work.seat_asked` and `work.brief_given`, so they never change.

The caller makes the rows, reads the text of the chosen numbers and writes down what was given.

## Tests

- `givelist_test`: every state with every origin, both limits at their edges, the order, folders above and inside, and the groups.
- `givelist_fuzz`: any 24 records against a second computation that sorts once and walks once.
