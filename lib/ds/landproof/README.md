# lib/ds/landproof

Does this answer of a build prove what a landing has to prove? Pure, no clock, no I/O. The caller owns the state (one `landproof`; all
zero is empty) and the room for one answer. The question is `lib/fmt/landquestion`, order and answer are `lib/fmt/buildask`.

**Whether the counts of an answer are green is said by the judge of `buildask` alone**, through its door `buildask_judge_by_digest`: the
question has the digest and the number of the targets, not their names. Here stands what a landing needs besides.

## The order

`landproof_order` makes the build order from a question and writes it. The caller fills in before what the question does not know: project,
limits, store, workspace, edit, table, machines to avoid. The rest is set:

| Order | From the question |
|---|---|
| `tree`, `against` | the git id of the tree and of the tree ahead on the left, the rest zeros: whoever builds has to find the tree by it |
| `required`, `policy`, `image`, `engine` | targets, rules, image, build program |
| `asker` | the digest of the question |
| `kind` | `latest` and `one`: `parents`; `good`: `whole` |
| `use`, `modes`, `part`, `targets` | always `land`, `release+san`, 1 of 1, empty |

`landproof_same` compares an order with a question: all rows of this table. Project, limits and store may differ. It believes `digest` in the
question and `key` in the order; reading and writing set both. The judge (the gate) and the number of required checks are only in the digest
of the question.

## The result

`landproof_judge` takes the question, the order, the rules for the engines, the answer and its number, the lines that clear its reds, and the
smallest level asked for. A number above 0 names one answer for ever.

| Result | When | May land | Build it |
|---|---|---|---|
| `GREEN` | the judge says green, at this level or a higher one | yes | |
| `RED_ALL_CLEARED` | each red has its line, and without the reds the judge says green | yes | |
| `RED` | a red has no line, a line is refused, or the red of another answer still stands | no | |
| `MISSING` | no answer, or one without a number | no | yes |
| `OTHER_QUESTION` | the order does not fit the question, or the answer has another key or asker | no | |
| `NOT_PROVEN` | the judge says so; `reason` has its word (a number of targets whose double does not fit 64 bits: `FEWER_TARGETS`) | no | yes |
| `MACHINE_FAULT` | the judge says so | no | yes |
| `LOWER_LEVEL` | all is right, but it was made at a lower level, or no known level was asked for | no | |

- **`landproof_may_land` is the only yes** (R2). It also says no when a line was refused, and for the use `one`, which moves no line.
- `landproof_build_it` is the last column: these three cost the author nothing. `LOWER_LEVEL` needs a better machine, not another try there.

## The first answer stays (R3)

One row for each question: its digest, the number of the answer that stands, and `green`, `red` or `cleared`. Only a green that is good
enough and a red of any level are entered. `stands` gives the number.

- A green after a red gives `RED`. A red after a green gives `RED` and stands from then on. Both set `differs`: ask whether a check is unsteady.
- While a red stands, only the lines for **this** answer clear it. A second red answer cannot, also not with a line for each of its own reds.
- When each red of the standing answer has its line, the row says `cleared`. If that answer was too thin or made at a lower level, a new one may
  follow: its green gives `RED_ALL_CLEARED`, never `GREEN`. Its red stands anew and needs lines of its own.
- 128 rows. The next question drops the oldest row: `dropped` is set and `dropped_question` names it. What was red there is forgotten.

## Clearing a red (R37)

A line names one check, a reason and a number. The reds are the rows of the answer and each rule of the house that is red and not on trial.
They need exactly as many lines as they are. When the number `red` of the answer is above 16, the others have no name: it stays `RED`,
whatever the lines say, and nothing is added up, so a count close to the end of 64 bits cannot wrap round to "no red". Red rules of the house
have rows of their own and do not count towards the 16: 16 reds and one red rule are cleared by 17 lines.

| Reason | Number |
|---|---|
| `UNSTEADY` | the answer in which this check alone was green, with the digest of its tree as in the order |
| `OWED_BY_LANDING` | the landing that broke it |
| `OWED_BY_AGREEMENT` | the agreement of this change that names the folder |

The first line that is refused is named in `refused_line`, the cause in `refusal`: `NOT_RED` (the check was not red, or has its line already),
`NO_REASON` (no known reason, or number 0), `OWN_ANSWER` (the red answer itself), `OTHER_TREE`, `OWED_HOLDS_GOOD` (for the line `good` nothing
is owed).

Not here: whether a line is true. That the check was green alone, that a landing owes it, and that the agreement covers the folder is the
word of who writes the line. Nor whose fault a red is (`lib/ds/landblame`).

## Tests

`landproof_result_test` has each result, `landproof_order_test` the order, `landproof_first_test` the rows, `landproof_cleared_test` the lines.
`landproof_fuzz` judges any sequence of answers to 160 questions on 0 to 128 rows: no `GREEN` after a red until its row was dropped, nothing
lands without a full answer, and nothing lands while a red of the answer that stands has no line. It also makes counts of reds at the end of
64 bits.
