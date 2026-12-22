# factory_work/run/pull: the parser of a pull request's check counts

A pure helper of the `run` subsystem (#308). No I/O, no allocation, no state. It reads the one line the
`gh-pull` row prints for a pull request's checks:

```
STATE TOTAL PASSED PENDING
```

`pull_state` (12 bytes) holds `total`, `passed`, `failed`, `pending` and `state` (`PULL_OPEN` 1, `PULL_MERGED` 2,
`PULL_CLOSED` 3), with zeroed reserved bytes.

- `pull_read(bytes, len, into)`: true only for one line, with or without its trailing newline: the state word
  `OPEN`, `MERGED` or `CLOSED`, single spaces, then three decimal counts with no leading zero (except `0`),
  each at most `PULL_COUNT_MAX` (9,999), and `passed + pending <= total`. `failed` is `total - passed - pending`.
  On false `into` is all zero.
- `pull_same(one, two)`: true when both are non-NULL and agree in state and all four counts.

Tests: `tests/pull_read_test.c` accepts the canned lines and refuses bad spacing, case, leading zeros, overflow,
sums over the total, missing numbers and trailing text; `tests/pull_fuzz.c` checks every accepted input's sums and
that printing it again gives the input without its newline.
