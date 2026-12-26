# lib/ds/scorebook

How often the work of a model was right, what it cost, and whether two models really differ. Pure, whole numbers only. The
table belongs to the caller: a cell for each job x class x model, 3,608 bytes of plain data, all zero is empty. It is meant
for up to `SCOREBOOK_CELLS_MOST` (512) cells. A cell keeps its last 64 pieces of work; the oldest goes first.

| Part | Content |
|---|---|
| `scorebook_note` | enters one fact about one piece. Only `TRIED` opens a piece; any other word about an unknown piece is refused |
| `scorebook_look` | one measure of a cell: hits, of how many, the share and its range |
| `scorebook_compare` | better, worse, no difference seen, or too few |
| `scorebook_sum` | price, tries and share of a limit of all pieces, and how many are open or accepted today |
| `scorebook_end_of` | what is known of one piece today |
| `scorebook_expect` | the price to reserve for the next piece |

## Measures

More is better in each of them.

| Measure | A piece counts when | Share |
|---|---|---|
| `GREEN_AT_ONCE` | it had a check | pieces whose first check was green |
| `NEVER_SENT_BACK` | it landed or was sent back | pieces no reader sent back |
| `ACCEPTED` | it ended more than 14 days ago | pieces that landed and were not taken back within 14 days |
| `RIGHT_FINDINGS` | its reader's figures are known | findings that proved right, of all findings |
| `FAULTS_NAMED` | its reader's figures are known | findings that proved right, of these and the faults missed |

## Rules

- **Green is not accepted.** A piece is open until it lands, and then for 14 days more. Taken back after exactly 14 days is
  still within them.
- **A piece ends once**: it lands or it is given up. `GIVEN_UP` means that the work went to another model or was dropped
  because of its faults. It is never accepted. Without this word the failures of a model would stay open for ever.
- **`ACCEPTED` leaves out every piece whose 14 days are not over, failures too.** A failure is known at once, a success only
  after 14 days: a busy model with many young pieces would look bad. So never divide the `accepted` of `scorebook_sum` by
  its closed pieces.
- **Tries add up**: price and share of a limit of all tries of a piece. Only the first check counts. The figures of a reader
  are replaced by newer ones.
- **Range**: Wilson, 95%, in millionths, the lower end rounded down and the upper end up. With fewer than 30 pieces, or a
  share of fewer than 30, `enough` is false, and share and range are 0. A comparison is then `TOO_FEW`.
- **Better** only when the two ranges do not touch.
- **Price to reserve**: the 9th of 10 known prices of the cell (rounded up), open pieces with what they cost so far. With
  fewer than 10 known prices it is the highest of the job, over all classes and models. A price of 0 is not known.

## What the numbers cannot show

- Different work is not equally hard: a model that gets the hard pieces looks worse.
- Two cells of 64 pieces show only large differences: from 70% it takes 91%, from 50% it takes 75%. A difference of 10 points
  needs about 200 to 400 pieces for each model, one of 5 points about 900 to 1,500. At 250 changes a week, shared by two
  models, that is about two weeks, and two months or more. One cell does not keep that many.
- A cell that gets more than 17 pieces a week, evenly spread, keeps fewer than 30 whose 14 days are over. `ACCEPTED` stays
  "too few" there.
- A piece that was sent back counts in `NEVER_SENT_BACK` before it lands, one that was not only when it lands. Many open
  pieces make this share a little low.
- The range takes each finding as if it stood alone. Findings of one piece often go together, so the true range is wider.

## Tests

| Test | Covers |
|---|---|
| `scorebook_note_test` | facts, refused facts, the oldest piece goes, a full table |
| `scorebook_judge_test` | accepted, taken back, given up, the 14 days |
| `scorebook_reader_test` | sent back, findings, too few of them |
| `scorebook_range_test` | ten known ranges and questions without sense |
| `scorebook_compare_test` | 29 and 30 pieces, touching ranges, 1,000 pairs of equal models (4 are called different) |
| `scorebook_expect_test` | the 9th of 10 prices, the highest of the job |
| `scorebook_fuzz` | any facts: refused ones change nothing, comparisons mirror, prices equal a sorted copy |
