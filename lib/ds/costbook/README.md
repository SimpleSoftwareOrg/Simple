# lib/ds/costbook

What jobs of a kind needed lately, in a small fixed table, and what the next one will need. Pure, whole numbers only. The
rows belong to the caller; a row is 464 bytes of plain data and all zero is empty, so the table can be part of a folded state.

| Part | Content |
|---|---|
| `costbook_row` | one kind or one class: the last 16 values of each of the seven expected figures of `demand`, newest first |
| `costbook_add` | enters one ended job in the row of its class and the row of its kind; true when an old row had to go. One call can push out two rows and still answers with one yes |
| `costbook_expect` | the `demand` of the next job, and for each of the nine figures where it came from |

## Rules

- **Kind** is a 64-bit digest the caller makes; 0 is "no kind" and enters the class only. **Class** is a small number of the
  caller. The caller leaves changing numbers and paths out of the text behind `kind`, else the table fills with kinds that
  never come back.
- **Times** are kept at a reference speed: time x `speed_milli` / 1000, rounded up, with the speed of the machine the job ran
  on. A speed of 0 is unknown and so are its times. There is no row for each machine.
- **Ladder**, for each figure alone: kind, class, first value of the caller, else unknown. An unknown figure is skipped.
- **Expected** is the lower median of the last 16 values.
- **Safe** (memory and disk space only) is the highest of the last 16 + 32 MiB. With fewer than 3 values of the kind it is
  the larger of kind and class. A first value is taken as it is, without a margin.
- **A job stopped for memory or disk space is not entered.** The question for its next try names what was allowed; the safe
  value is then at least twice that (`COSTBOOK_FROM_STOP`). 0 or unknown means that it was not stopped.
- **Largest machine.** A safe value above it is cut to it when the highest value seen fits there, also for a next try. It is
  not cut when a try was stopped with all of the largest machine: that job is too large. Unknown means no cut.
- **Place.** A row is looked for in 8 slots from its hash. When others hold all 8, the one with the smallest `used_at` goes.
  `ended_at` is a number of the caller that never falls, such as a count of ends or seconds.

There is no safe run time and no time limit here: 16 values cannot answer "longer than 99 of 100".

## Tests

| Test | Covers |
|---|---|
| `costbook_expect_test` | the ladder, speeds, new behaviour, unknown figures |
| `costbook_safe_test` | safe values, stopped jobs, the largest machine |
| `costbook_table_test` | which row goes; nothing is written outside 0, 1, 8 and 4,096 rows |
| `costbook_sorted_test` | 10,000 random ends against a sorted copy of the last 16 values |
| `costbook_fuzz` | any ends and questions: a safe value is never below the expected one |
