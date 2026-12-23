# lib/fmt/deskplan/address

Rules for hosts and paths in a plan. It has no I/O, no allocation and no writable static data. Depends on `//lib/base/core`.

## Interface

- `deskaddress_host(host, bad_at)`: judges an exact host name.
- `deskaddress_host_pattern(pattern, bad_at)`: the same, and `*.` may stand in front.
- `deskaddress_is_wildcard(pattern)`: tells whether a pattern starts with `*.`.
- `deskaddress_is_test_host(host)`: tells whether a host is strictly below `.test.example`.
- `deskaddress_path(path, bad_at)`: judges a path. The caller limits the length.
- `deskaddress_path_matches(path, pattern)`: a pattern that ends in `/` matches everything that starts with it. Any other pattern
  matches only itself.

`bad_at` gets the byte offset of the first refused part.

## Limits and refusals

- A host has 4 to 128 bytes, lowercase ASCII, at least two labels of 1 to 63 bytes. The last label has letters only, at least two.
  So `localhost` and every spelling of a number are refused, and so are a port, a user part and a dot at the end.
- `*.` covers any depth. It needs two labels after it. `DESKADDRESS_BAD_WILDCARD` is the answer when there are fewer, or when they
  are only a public ending: two letters with `co`, `com`, `net`, `org`, `gov`, `edu` or `ac` before them.
- A path has at least 2 bytes, starts with one `/`, and holds only `A-Z a-z 0-9 . _ ~ - /`. Refused: `//`, a segment `.` or `..`.
