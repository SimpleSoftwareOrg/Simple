# lib/fmt/kernkeys

Reads the small text files of `/proc` and cgroup v2 that hold names and values. Pure: the caller gives the text; no I/O, no allocation, no
writable static data.

| Function | Reads | Files |
|---|---|---|
| `kernkeys_find` | `name value` (one space) or `name: value` with or without ` kB` (any number of spaces) | `meminfo`, `memory.stat`, `cpu.stat` |
| `kernkeys_pressure` | the `total=` microseconds of the `some` or `full` line | `*.pressure` |
| `kernkeys_limit` | one line: `max`, `N`, `max PERIOD`, `N PERIOD` | `memory.max`, `memory.high`, `memory.swap.max`, `cpu.max` |
| `kernkeys_cpus` | one line such as `0-3,8`, rising, processors 0 to 1,023 | `cpuset.cpus.effective`, `cpu/online` |
| `kernkeys_own_group` | the path of the `0::` line, a slice of the caller's text | `/proc/self/cgroup` |

- Every function returns false and leaves its output as it was when the name is missing, the form is another one, a number is too large, or
  the last line has no line feed. So a cut text never gives a shorter number.
- A value is returned as written. `kB` is not turned into bytes.
- `kernlimit.none` is "no limit"; false is "not readable". `period_us` is 0 when the file has none.
- An empty list of processors is refused. Processor N is bit `N % 64` of `word[N / 64]`.
- What a missing file means, tables with several columns and all arithmetic are the caller's work.
