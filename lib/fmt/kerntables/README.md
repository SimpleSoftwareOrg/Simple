# lib/fmt/kerntables

Reads the kernel files that hold one row per thing. Pure: the caller gives the text; no I/O, no allocation, no writable static data.

`kerntables_open` puts a cursor on a text; then one reader is called until it returns false.

| Reader | File | Row |
|---|---|---|
| `kerntables_cpu` | `/proc/stat` | the `cpu` row (`all`) and each `cpuN` row with its ten counters; stops at the first other row |
| `kerntables_disk` | `/proc/diskstats` | device number, name, operations, sectors of 512 bytes, milliseconds; 14 fields or more |
| `kerntables_card` | `/proc/net/dev` | name, bytes received and sent; heading rows (a `|` and no colon) are skipped |
| `kerntables_group` | cgroup `io.stat` | device number, `rbytes`, `wbytes`, `rios`, `wios` in any order; other names are skipped |

- **`broken`** is set when a row has another form, a number is too large, or the last line has no line feed. The reader then returns false
  and gives no more rows. A caller that sees `broken` after the last row drops the whole file and never adds up a part of it. On false the
  row is as it was. A text cut exactly behind a full row cannot be noticed here.
- Names are slices of the caller's text.
- The millisecond fields of `diskstats` are 32 bit in the kernel and pass their end; take the difference in 32 bit. A larger one is `broken`.
- An `io.stat` row without any of the four values is skipped; one with only some of them is `broken`, so that a missing value is never 0.
  Several device numbers before the values: the values belong to the last one.
- Which devices count and the difference between two readings are the caller's work.
