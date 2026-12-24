# lib/fmt/hwline

One CSV line for a sample of a machine's use, shared by the program that writes it and everything that reads it. Pure: no I/O, no allocation,
no writable static data.

## Columns

| Place | Name | Unit | Type |
|---|---|---|---|
| 1 | `at_ms` | milliseconds since 1970-01-01 UTC, end of the interval | u63 |
| 2 | `span_ms` | milliseconds that really passed | u32 |
| 3 | `fold` | `one`, `mean`, `min` or `max` | word |
| 4 | `seen` | seconds inside | u32 |
| 5 | `machine` | label, 1 to 32 bytes from `a-z 0-9 -` | word |
| 6 to 10 | `cpu_size`, `cpu_ours`, `cpu_others`, `cpu_free`, `cpu_ours_limit` | thousandths of a thread | u63 or empty |
| 11 | `cpu_ours_held` | per mille of the periods in which the quota held us | u63 or empty |
| 12 to 23 | `mem_size`, `mem_ours`, `mem_others`, `mem_free`, `mem_ours_limit`, `mem_cache`, `mem_tmpfs`, `mem_tmpfs_ours`, `swap_size`, `swap_ours`, `swap_others`, `swap_free` | KiB | u63 or empty |
| 24 to 29 | `cpu_wait`, `cpu_wait_ours`, `mem_wait`, `mem_wait_ours`, `io_wait`, `io_wait_ours` | per mille of the interval | u63 or empty |
| 30 to 33 | `read_ops`, `read_ops_ours`, `write_ops`, `write_ops_ours` | operations per second | u63 or empty |
| 34 to 40 | `read_kib`, `read_kib_ours`, `write_kib`, `write_kib_ours`, `net_size_kib`, `net_in_kib`, `net_out_kib` | KiB per second | u63 or empty |
| 41 | `cpu_heat` | degrees Celsius | u63 or empty |
| 42 | `self_cpu_us` | microseconds of CPU that the sampler used | u63 or empty |
| 43 | `lost` | lines not written | u63 or empty |
| 44 | `bent` | dimensions whose parts had to be bent to fit | u63 or empty |
| 45 to 46 | `disk0_size_kib`, `disk0_free_kib` | KiB | u63 or empty |
| 47 | `disk0_busy` | per mille of the interval | u63 or empty |
| 48 | `disk0_write_wait_us` | microseconds | u63 or empty |
| 49 to 50 | `disk0_read_kib`, `disk0_write_kib` | KiB per second | u63 or empty |
| 51 | `disk0_heat` | degrees Celsius | u63 or empty |
| 52 to 53 | `disk1_size_kib`, `disk1_free_kib` | KiB | u63 or empty |
| 54 | `disk1_busy` | per mille of the interval | u63 or empty |
| 55 | `disk1_write_wait_us` | microseconds | u63 or empty |
| 56 to 57 | `disk1_read_kib`, `disk1_write_kib` | KiB per second | u63 or empty |
| 58 | `disk1_heat` | degrees Celsius | u63 or empty |
| 59 | `whole` | always 1, so that a cut line is noticed | 1 |

## Rules

- The header and every line have 59 fields, a comma between them and a line feed at the end. No spaces, no quotes.
- An unknown value is an empty field and `HWLINE_UNKNOWN` in the record. It is never written as 0. A value below 0 cannot be written.
- A number has no sign and no leading zeros. u63 ends at 9223372036854775807.
- The longest line is 1,142 bytes with its line feed (`HWLINE_WORST`); a buffer of `HWLINE_LONGEST` (1,280) holds it and the header too.
- `hwline_write` and `hwline_write_header` append all or nothing: on false the buffer is as it was.
- `hwline_read` takes one line with its line feed, only exact output of `hwline_write`, and fills the caller's record in place; on false the
  record is zeroed.
- A record has 480 bytes and a stack frame may have 512: keep records and texts as static data or in the caller's storage.
