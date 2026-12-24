# lib/sim/apprules

The numbered rules of one app ("the payments of an order never exceed its price") as checks over its stored records. A
simulated run hands over every record and learns which rule was broken, by part and number, and at which record.

It reads no file, no clock and allocates nothing. The caller brings one `apprules` (under 4 KiB), the table and the memory of
the rules; all three must stay as long as the run.

## Use

1. `apprules_init(rules, config)` takes a table of at most 64 rows. It says false for a row out of form, for the same part and
   number twice, and for memory that is too small. A refused table judges nothing.
2. `apprules_see(rules, record)` hands one record to every rule. False means that no rule got it: opening, commit and import
   records are no events, and a received record without its bytes must be resolved first.
3. `apprules_end(rules)` asks the rules with a `check_end`. Call it when the app is quiet, as often as you like: what is still
   broken then counts again.
4. `apprules_first` is the row of the rule that broke first, NULL when none did. When several break at one record it is the
   first of them in the table. `apprules_broken` counts the broken rules, `apprules_row_at` gives every row.

| State | `apprules_word` | Meaning |
|---|---|---|
| `APPRULES_NOT_CHECKED` | `not checked` | the row has no `check`; nobody looks at this rule |
| `APPRULES_NEVER_LOOKED` | `never looked` | there is a check, but it found nothing to judge. This is not the same as fine |
| `APPRULES_HOLDS` | `holds` | it judged `looked` times and found nothing |
| `APPRULES_BROKEN` | `broken` | `broken` of the `looked` answers were bad. It stays broken until the next `apprules_init` |

`first` of a row is the place where it broke first: number and system of the record, as they stand in the record. With `at_end`
it broke when `check_end` was asked, and the record is the last one before that.

## Writing a rule

- `check(memory, record)` answers `APPRULES_SAYS_HOLDS`, `_BROKEN` or `_NOT_MINE`. Any other answer counts as broken. Say
  "not mine" also when you only remember something: `looked` shall count what was judged.
- `check_end(memory)` is for rules such as "every order ends". It changes nothing. It needs a `check` beside it.
- A check is pure. It uses only its record and its own memory, `memory_bytes` long, zero at the start, NULL when it asked for
  none. It gets no pointer to the memory of another rule; nothing stops a check that writes behind its own.
- The memory of every rule begins at a multiple of 16. When that of the config does too, it needs the sum of all rows, each
  but the last rounded up to 16; else up to 15 bytes more.
- Look at the length of a record before its fields. When the memory is full, answer "not mine" for what no longer fits.
- The test of a rule begins with its number: `r3_payments_never_exceed_the_price`.

## The list a person reads: `rules.tsv`

It stands beside the checks, in `apps/NAME/rules/`. One line for each rule, four fields with one tab between them, a line feed
after every line, UTF-8. No heading, no comments, no empty line.

| Field | Form |
|---|---|
| part | name of the design in which the rule was agreed: words of small letters, digits and `_`, each beginning with a letter, with dots between them, at most 64 bytes |
| number | 1 to 999, without zeros in front. It counts inside its part and is never used again there |
| state | `checked`, `not checked`, or `ended` for a rule that was given up |
| sentence | that of the agreed text, byte for byte. No control characters, no space at either end |

An example, the three rules of the tests (`tests/apprules_shop.c`):

```
shop.orders	1	checked	Every order ends.
shop.payments	1	checked	The payments of an order never exceed its price.
shop.payments	2	not checked	A payment is asked for once.
```

- A line stays for ever. A changed rule gets a new number, and the old line becomes `ended`.
- At most 64 lines are not `ended`. These are the rows of the table: `checked` with a `check`, `not checked` without one.
- This package reads no list. `apprules_init` only refuses a part, number or sentence that would not fit into one.

| File | Checks |
|---|---|
| `tests/apprules_shop_test.c` | a small invented shop: its rules, the states, the end, two equal runs |
| `tests/apprules_table_test.c` | naming, memory, every refusal |
| `tests/apprules_fuzz.c` | random records of the shop, also with more orders than its rules have room for: each rule answers alone, with memory of exactly its size, as in company |
