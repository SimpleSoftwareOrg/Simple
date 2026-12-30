# lib/fmt/alarmline

One line for one open alarm, and a head line with the count above the whole list, the same for every program that watches something. Pure: no
I/O, no allocation, no writable static data.

## Form

`T` is one tab, `L` one line feed. The alarm line comes COUNT times.

```
look-1 T WATCHER T AT_MS T COUNT L
alarm-1 T KIND T SUBJECT T SINCE_MS T UNTIL_MS T RUN T TITLE T WORDS L
```

| Field | Rule |
|---|---|
| WATCHER, KIND | 1 to 32 bytes: a letter `a-z`, then `a-z 0-9 - _` |
| SUBJECT, TITLE, WORDS | 1 to 64, 1 to 96 and 0 to 480 bytes of UTF-8 without control characters (below U+0020, U+007F to U+009F) |
| numbers | decimal up to 18446744073709551615, no sign, no zero in front; times are milliseconds since 1970-01-01 UTC |
| UNTIL_MS, RUN | the end or limit, and the number of the agent run; empty means none, which is 0 in the record; a written `0` is refused |
| COUNT | 0 to 256, exactly the number of lines behind the head; nothing follows the last line |

A **look** is always the whole list of what is open: what is missing is over. So a look that was cut is refused whole. The same kind and subject
twice in one look is refused too. How many alarms one watcher may have is not decided here.

## Functions

- `alarmline_read` takes one line with its line feed, `alarmline_read_look` a whole look. On false the record is all zero.
- `alarmline_next` takes the first line of `rest` and moves `rest` behind it; on false `rest` stays. Walk over `look.alarms` with it.
- `alarmline_write` and `alarmline_write_head` append all or nothing: on false the buffer is as it was. A line has at most 747 bytes, a head 65.
- `alarmline_cause` gives the 16 bytes that name an alarm: the first 16 bytes of the SHA-256 of kind, one tab, subject. For `command-stuck` and
  `machine 1` that is `12e8cb8d7012639b7a32062fb89d6171`.

Texts in a record point into the text that was read.

## For writers and readers

- `alarmline_write_head` cannot see the lines that follow. Read a finished look once with `alarmline_read_look` before you send it.
- In another language, split at the line feed only. `splitlines()` of Python also cuts at U+2028, which is allowed here.
- Characters that show as nothing are not refused. Whoever draws the text sees to them.

## Rules and their tests

| Rule | Test |
|---|---|
| a cut look is refused | `a_look_that_was_cut_is_refused_whole` |
| nothing behind the last line | `more_lines_than_the_count_are_refused` |
| no cause twice | `the_same_cause_twice_is_refused` |
| at most 256 alarms | `a_look_takes_256_alarms_and_no_more` |
| one form for each record | `each_wrong_field_is_refused`, `a_random_record_comes_back` |
| limits in bytes | `one_byte_too_many_is_refused`, `the_limit_counts_bytes` |
| clean text | `control_characters_and_bad_utf_8_are_refused` |
| all or nothing | `the_longest_line_has_747_bytes`, `a_refused_head_leaves_the_buffer` |
