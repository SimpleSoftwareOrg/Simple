# tools/crew/dispatch

Compares the rules of `lib/ds/dispatchrule` with what a lead did on recorded days. It switches nothing on.

    dispatch DAY [DAY...]

Each `DAY` is the file of one day, the oldest first. The same day twice is refused.

## Output

First a line for each event that a rule would have answered differently: day, line in the file, rule, its answer, what the lead did.
Then a line for each rule:

| Column | Counts |
|---|---|
| `same` | the rule decides, and the lead did the same |
| `different` | the rule decides, and the lead did something else |
| `not_decided` | the event fits the rule, but goes to the lead (it fits a second rule, or touches money, rights, deleting or people from outside), or nobody wrote down what the lead did |
| `cases` | `same` and `different` on whole days only |
| `ready` | `ready` or `not ready` |

**A rule is ready** when it has no `different` on any of the days given, at least 20 `cases`, and at least 2 of the days are whole. A
part of a day can block a rule but never help it. Give every recorded day: a day that is left out cannot speak against a rule.

At the end: days, whole days, events, how many a rule answers, how many are left to the lead.

| Exit code | Meaning |
|---|---|
| 0 | done, whether or not a rule is ready |
| 1 | usage |
| 2 | a file cannot be read or has 8 MiB or more, a line is refused, or a day is not later than the one before |
| 6 | the output cannot be written |

On any code but 0 the output is not complete. All memory is static, about 11 MB.

## The file of a day: `dispatch_read.h`

Text with tabs, each line with its line end.

    day	2026-12-01	whole	2
    what	state	item	job	open	touches	did
    run	done	104	coder	no	nothing	next_step
    asked	done	111	critic	yes	rights	own

- First line: the day, `whole` or `part`, and the number of events, at most 65,536. So a file that was cut or grew is refused. Only who records
  knows whether a day is whole.
- `what`: `run`, `check`, `landing`, `asked`, `answered`, `limit`, `place`, `interface`, `other`. What has no kind of its own is `other`.
- `state`: `done`, `failed`, `lost`, `lost_again`. `item`: a whole number, 0 without one. `open`: `yes`, `no`.
- `job`: `none` or a job of `lib/ds/crewrole`. `touches`: `nothing`, `money`, `rights`, `deleting`, `outside`.
- `did`: `next_step`, `wake`, `repeat`, `tell`, or `own` for anything else, also for nothing. Empty means that nobody wrote it down.

`dispatch_read` answers 0, or the number of the first line it refuses; then nothing it wrote may be used. Real days stay outside
this repository; the day in the tests is invented.

## Tests

| Test | Covers |
|---|---|
| `dispatch_read_test` | every word; each refusal with its line; the largest day |
| `dispatch_count_test` | what blocks a rule and what makes it ready; what counts as not decided |
| `dispatch_day_test` | an invented day with 60 events: the rule of each, and the whole output for two such days |
| `dispatch_fuzz` | what is accepted lies within the limits; the counts agree; one day never makes a rule ready |
