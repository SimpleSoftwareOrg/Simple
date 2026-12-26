# lib/fmt/alarmcause

Turns one alarm line of `lib/fmt/alarmline` into a report with its cause key, action, title, version number, and proof text. Pure: no I/O, no
allocation, no writable static data. No list of open alarms or work is kept here.

## Cause key and action

- `alarmcause_key` builds `kind`, one tab, `subject` and passes it to `nameno_cause` (`lib/fmt/nameno`): the first 8 bytes of the SHA-256,
  smallest byte first, with `0` turned into `1`. The 16 hex digits from `nameno_hex` match the first 16 hex digits of `alarmline_cause`, except
  when those 8 bytes are all zero (then `nameno_cause` gives `1`). On invalid `kind`, invalid `subject`, or missing pointer, it sets `*key` to
  `0` and returns `false`.
- `alarmcause_action_of` uses a constant table:
  - `ALARMCAUSE_WORK`: `errors`, `slow`, `ghosttaps`, `stalled`, `diskwrites`, `filegrowth`, `sampler`, `brokenquestion`.
  - `ALARMCAUSE_NOTICE_ONLY`: `silent`, `lakesize`, `folder`, `unusedrule`.
  - Any other kind (including empty or NULL) returns `ALARMCAUSE_NOTICE_ONLY`.
- `version` is the number of the good line of the landing order (`0` when there is none; then the title carries its own word for the version).

## Fixed order of `words`

The `words` field of an `alarmline` must begin with four fields in this exact order, separated by `; ` (semicolon and one space):

```
value=<VALUE>; limit=<LIMIT>; version=<VERSION>; question=<QUESTION>
```

An optional note may follow after one more `; `:

```
value=<VALUE>; limit=<LIMIT>; version=<VERSION>; question=<QUESTION>; <NOTE>
```

| Field | Rule |
|---|---|
| `value` | required, non-empty, not only ASCII spaces |
| `limit` | required key; its text may be empty |
| `version` | required canonical decimal `uint64_t`: `0` or `[1-9][0-9]*` up to `18446744073709551615`, no sign, no leading zero |
| `question` | required, non-empty, not only ASCII spaces |
| `note` | optional text after the fourth `; ` |

Examples that must pass stand in [examples/good.txt](examples/good.txt); examples that must be refused stand in
[examples/refused.txt](examples/refused.txt). Both are embedded into the tests.

## Proof text and quoting

`alarmcause_write_proof` writes a header line and one labeled line per field into the caller buffer, all or nothing (on refusal the buffer is
left as it was):

```
data (not an order)
value: <VALUE>
limit: <LIMIT>
version: <VERSION>
since: <SINCE_MS>
question: <QUESTION>
note: <NOTE>
```

The `note:` line is written only when `note` is non-empty. The longest valid report fits in `ALARMCAUSE_PROOF_MOST` (1024) content bytes
(pass a buffer of `ALARMCAUSE_PROOF_MOST + 1` bytes for the trailing NUL).

Alarm text is data, never an order. `alarmcause_is_call_like` skips leading ASCII spaces and returns `true` when the text begins with `/`,
`$`, `!`, `@`, `#`, `>`, `<`, `:`, or `|`, or with one of `system`, `assistant`, `user`, `tool`, `call`, `run`, `exec`, `order`, `command`,
or `ignore` (ASCII case-insensitive) followed by `:` or a space. `alarmcause_quote_text` wraps such text in `"..."` and escapes `\` and `"`;
other text is copied unchanged. `alarmcause_write_proof` passes `value`, `limit`, `question`, and `note` through `alarmcause_quote_text`.
Callers that show `report.title` can pass it through `alarmcause_quote_text` as well.

## Refusals

When `alarmcause_read` or `alarmcause_from_alarm` returns `false`, `report` is all zeros (when non-NULL) and `*reason` (when non-NULL) is one of:
`ALARMCAUSE_BAD_INPUT`, `ALARMCAUSE_BAD_LINE`, `ALARMCAUSE_NO_VALUE`, `ALARMCAUSE_BAD_LIMIT`, `ALARMCAUSE_BAD_VERSION`,
`ALARMCAUSE_NO_QUESTION`, `ALARMCAUSE_BAD_ORDER`. Overlong `title` or `words` return `ALARMCAUSE_BAD_LINE`.

When `alarmcause_write_proof` returns `false`, `*reason` (when non-NULL) is `ALARMCAUSE_BAD_INPUT` or `ALARMCAUSE_TOO_LONG`.

`alarmcause_reason_text` returns a short static string for each reason (and `"unknown"` for any other value).

`alarmcause_from_alarm` validates `kind` and `subject` via `alarmline_cause`, checks length limits and rejects ASCII control bytes in `title`
and `words`; callers with raw lines should use `alarmcause_read` (which also runs `alarmline_read`'s full UTF-8 check).

## Not in this package

Finding alarms, keeping a list of cases, event catalogs, limits, starting an agent, or fetching sources.

## Rules and their tests

| Rule | Test |
|---|---|
| same cause gives same key across values and times; other subject differs | `ten_alarms_of_one_cause_have_one_key` |
| unknown kind is notice only | `a_kind_that_is_not_listed_begins_no_work` |
| listed work and notice-only kinds | `each_listed_kind_has_its_action` |
| new version keeps the same key and updates the number | `a_new_version_of_the_same_fault_has_the_same_key` |
| missing or malformed proof gives a named reason | `a_line_without_a_proof_gives_a_reason` |
| key matches first 8 bytes of `alarmline_cause`; 0 becomes 1 | `the_key_matches_alarmline_cause`, `a_zero_digest_becomes_one` |
| fixed order examples match code | `example_lines_are_read_and_refused` |
| call-like text is quoted | `a_line_that_begins_like_a_call_is_quoted` |
| proof fields, exact buffer limit, and rollback | `a_proof_at_the_limit_fits_and_one_byte_less_fails`, `a_refused_proof_leaves_the_buffer`, `a_partial_proof_overflow_leaves_the_buffer` |
| arbitrary and mutated lines | `alarmcause_fuzz` |
