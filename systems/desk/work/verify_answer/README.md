# desk work verify_answer helper

Stateless parser that turns one verifier text into a closed answer code for `systems/desk/work`.
It parses JSON with `lib/fmt/jpull` and depends on the work catalog and the playbook limits.

## Wire form of an answer

The reply is one JSON object, optionally surrounded by JSON whitespace, at most 256 bytes.
The object has the exact keys its question allows, each once, in any order:

| Question id | Answer values | Extra keys |
|---|---|---|
| `session_alive` (1), `no_blocker` (2), `screen_matches` (3), `preview_matches` (5), `submit_ready` (6) | `yes`, `no` | none |
| `locate_control` (4) | `point` | `x` in `0..1279`, `y` in `0..799` |
| `readback_outcome` (7) | `present`, `absent`, `ambiguous` | none |
| `choose_next_step` (8) | `step` | `id` in the listed step ids |

Numbers are decimal unsigned integers with no sign, fraction or exponent.
Examples: `{"answer":"yes"}`, `{"answer":"point","x":12,"y":700}`, `{"answer":"step","id":3}`.

## Results and limits

- `verify_answer_parse` fills `answer_code`: `WORK_VERIFY_YES` for `yes` and for a valid `step` answer,
  `WORK_VERIFY_NO`, `WORK_VERIFY_POINT`, `WORK_VERIFY_PRESENT`, `WORK_VERIFY_ABSENT`,
  `WORK_VERIFY_AMBIGUOUS`, or `WORK_VERIFY_BAD_REPLY` on every refusal.
- `point_x` and `point_y` are set only for `point`; `step_id` is set only for `step`; other fields stay zero.
- The allowed step id list has `0..64` entries; an empty list, a count over 64, a null list or an id outside
  `1..64` is a bad reply.
- Every malformed JSON, extra or repeated or missing key, trailing value, string outside the question's set,
  coordinate outside the frame, number with sign, fraction or exponent, unknown question id, or reply over
  256 bytes is `WORK_VERIFY_BAD_REPLY`.
- No byte of the reply text is copied to the result or stored anywhere but the parser's own stack.
- No allocation, writable static data, I/O or module state. The parser uses 0 bytes of static memory and
  `sizeof(jpull_t)` (240) plus 32 bytes of local token scratch on the stack, with the remaining locals inside
  the 512-byte frame budget.

## Tests

`tests/` holds `verify_answer_accept_test.c`, `verify_answer_reject_test.c`, the refusal audit tests
`verify_answer_audit_answer_test.c`, `verify_answer_audit_point_test.c`, `verify_answer_audit_step_test.c`,
`verify_answer_audit_reply_test.c`, their shared kit `verify_answer_audit_kit.c`, and `verify_answer_fuzz.c`.
