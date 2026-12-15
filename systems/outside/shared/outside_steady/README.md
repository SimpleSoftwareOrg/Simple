# outside_steady

iCash puts our request number, and D1 the time its query took, into every answer. Two answers with the same data
therefore never had the same bytes, and the store of answers (named by content) kept a new file for each. These two
functions set exactly those values to `0` before an answer is stored, so an unchanged answer is the file that is
already there.

**A stored answer is therefore not byte for byte what the service sent.** It differs in these places only:

| Function | Place | Value |
|---|---|---|
| `outside_steady_icash` | the first member of the answer, `{"nonce":"<digits>"` | the digits become `0` |
| `outside_steady_d1` | `result[0].meta.timings.sql_duration_ms` | the number becomes `0` |
| `outside_steady_d1` | `result[0].meta.duration` | the number becomes `0` |

Since December 2026, with the release that brought this package. Older stored answers stay as they were received. A
stored answer shows which kind it is: the values are `0` in a settled one. The time of the exchange is in the log, and
the request number is in no rule: nothing in Simple compares iCash's echoed number with the one we sent.

## What is never changed

Both functions take the bytes and their number and give the new number; when the answer is not exactly of the known
shape, no byte changes and the number comes back as it was. Every other byte stays as received: nothing is parsed and
written again, so order, number forms and escapes are the service's own.

- The places are fixed by position, not by name. A column called `duration`, `nonce` or `meta` inside a row stays.
- iCash: only a list answer, `{"nonce":"…","status":1,"data":{"TotalRecords":…,"Data":[` up to a final `]}}`. An error,
  a status other than 1 and the answer to a write do not match. The rows between the two ends are not looked at.
- D1: only the answer to one query that changed nothing: from `],"success":true,"meta":{"served_by":"` to the very end
  every byte is checked, with `"changes":0`, `"changed_db":false`, `"rows_written":0`, no errors and no messages. The
  answer to a write, an error, an answer to two queries, or a member that is new or missing does not match.

The HTTPS driver calls them through the binding's `settle` (`lib/drv/https`), only for an answer with status 200 that
goes to a blob, and after its check for echoed secrets. The requests that write to either service ask for no blob,
so their answers do not come here, and would not match if they did. If a service changes its shape, answers are stored as received again and the store grows as before:
the hourly number of new files shows it.

## Files

| File | Holds |
|---|---|
| `src/steady_icash.c`, `src/steady_d1.c` | the two shapes |
| `src/steady_reader.c` | the byte reader and the replacement |
| `tests/outside_steady_test.c` | both shapes, rows with the same names, writes, errors, new shapes, every cut length |
| `tests/outside_steady_fuzz.c` | any bytes, built answers and answers with one byte changed: the result is the input, or the input with only those values `0` |
