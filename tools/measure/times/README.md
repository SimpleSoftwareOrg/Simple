# tools/measure/times

`timesprint < times-YYYY-MM-DD.rows > times.csv` turns the request times of a day ([`lib/io/reqtime`](../../../lib/io/reqtime/README.md))
into CSV with the names of the columns first. `timesprint --taps` prints the taps of the same file instead: `told_us`, `kind`, `ended`, the numbers of its
one or two requests (`began_us` of their rows, 0 for none) and the times on the device in milliseconds, 0 for not known. When `ended` is not `drawn`, `drawn_ms` is the time until the tap ended so: the person waited at least so long. No field needs quotes: names hold only `a-z 0-9 . _ / -`.

Bytes that are no row, for example a row torn by a power cut, are skipped until the next row begins. The numbers of rows, of rows
of the other kinds and of skipped bytes go to standard error.

| Exit code | Meaning |
|---|---|
| 0 | done |
| 2 | wrong call |
| 3 | the input cannot be read |
| 4 | the output cannot be written |
