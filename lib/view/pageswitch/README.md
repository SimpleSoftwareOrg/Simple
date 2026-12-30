# pageswitch: comma-separated switch lines

Pure parser with no state of its own. Reads one line against a caller-provided table of at most 64 allowed names and returns a `uint64_t` bit set.

- Names are separated by a single `,`; ASCII spaces and tabs around a name are trimmed.
- Repeats are allowed; an empty line or blanks-only line yields an empty set (`bits = 0`, `understood = true`).
- Names are matched exactly and case-sensitively.
- Any unknown or empty entry (leading, trailing or doubled `,`) makes the whole result not understood (`bits = 0`, `understood = false`).
- `pageswitch_read_known` reads the same line for a switch where doing less would open something: the known names keep their bits, an unknown or empty entry is
  passed over, and the answer is still "not understood" with the first bad entry in `bad`.
- `bad` holds the first bad entry, truncated to 32 bytes; empty entries report `(empty)`, non-printable ASCII or non-ASCII bytes report `(not readable)`.

## Hostile input bound

`pageswitch_read` makes one linear pass over `line`: `core_str_split_once` advances past each `,`, `pageswitch_trim` skips leading and trailing blanks inside that slice, `pageswitch_find` checks at most `count <= 64` entries, and `pageswitch_printable` checks each byte of the first bad slice once; later bad slices are only looked up. No search restarts on earlier bytes.

## Tests

`tests/pageswitch_test.c` covers empty lines, blanks, repeats, edge and doubled commas, prefix/suffix/case mismatches, non-ASCII and control bytes, 32-byte truncation, 4,096-byte inputs and `count > 64`. `tests/pageswitch_fuzz.c` checks that every output is either known bits or a printable not-understood entry, never both.
