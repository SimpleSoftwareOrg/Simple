# cases_words

The argument readers and plain reply words of the case files' tools (feature plan R-10, F537), a helper library of the
`cases` subsystem used by `cases.ask`. It depends on `lib/` libraries and the shared `house_roles` only, so it holds no
catalog or module type; `cases.ask` checks with static assertions that its bounds equal the catalog's (the five status
words, three places, three levels, the 1,024-row offset and the days 2000-01-01 to 2099-12-31).

- Arguments: `cases_words_id`, `cases_words_offset`, `cases_words_day` (YYYY-MM-DD within the century),
  `cases_words_pick` (one word of a list), `cases_words_text` (a length range and `cases_words_text_holds`: valid UTF-8,
  no control characters except new line and tab in long texts) and `cases_words_flag`. Each failure says what is wrong
  through the `args` reader; all but `cases_words_day` give the value itself: 0, no text (`ptr` NULL) or the given flag when it
  is absent or refused, so an ask looks at the reader before it uses any of them.
- Words: names from `house.roles`, the venue's local day, club night and time (`CASES_WORDS_UTC_OFFSET_S` with daylight saving
  through `eutime`), the yearly `YYYY-nnn` number, status, place and grant level.

`cases_words_put_table` writes one table's fill and its warning at 80% (`cases_words_nearly_full`).

## Tests

`cases_words_test` pins the text rule, the venue day at local midnight, the club night at local noon, the id, day, offset, choice, text and flag
readers and their refusals; `cases_words_fuzz` sends random bytes to every reader and checks the bounds of what each
accepts.
