# post_step

One table says what a person does next about a post. No state, no events, values only.

`post_step_of` takes twelve facts and gives the first row that fits. A fact holds exactly one value, written as one bit; a row names for each
fact the values it takes, 0 for any. Three facts are derived (`post_step_values`):

| Derived fact | Meaning |
|---|---|
| `CHANGES` | Simple changes this message by itself: the right is there, the place is the same, the number is known |
| `DELETES` | the same for a deletion |
| `LEAVES` | the message has to go: by itself, by a person's hand, or nobody has asked for it yet |

A row has a number and a kind of step (`POST_STEP_DO_*`). The words belong to the callers. `../post_stand` reads the facts from the books.

- `src/post_step_rows.c` is the table. The order counts: what is still open comes first, then a message that has to go, then one that may be
  online, then one that is online and wanted, then nothing online.
- `tests/post_step_rules.c` says which combinations never occur and what no row may do, for example name `withdraw` for a message that is
  wanted. `tests/post_step_test.c` goes through every combination. A new row or fact is right only when that test passes.
