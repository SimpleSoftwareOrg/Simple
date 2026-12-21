# desk work verify_question helper

Stateless builder that turns one closed verifier question into one provider-neutral JSON object for
`systems/desk/work`. It writes JSON with `lib/fmt/jw` and uses the work catalog question and field codes and the
playbook frame, label and step limits. It stores nothing and performs no I/O.

## Wire form of a question

Keys appear in this order: `question`, `region`, `answers`, one optional target key, `rule`.

| Field | Value |
|---|---|
| `question` | Closed catalog question name; the table below lists all eight names |
| `region` | `[x,y,w,h]` inside `1280x800`, with `w > 0` and `h > 0` |
| `answers` | Exact wire answer names of `verify_answer`: `["yes","no"]`, `["point"]`, `["present","absent","ambiguous"]`, or `["step"]` |
| `locate_control` target | `"label":"<JSON string>"`, escaped by the writer |
| `preview_matches` target | `"field":"<field name>"` and `"text":"<spliced field text>"` |
| `choose_next_step` target | `"steps":[id,id,...]`, each id in `1..64` |
| `rule` | One fixed sentence for that question id; the text is escaped as a JSON string |

Field codes `1..10` map to `title`, `short_text`, `body_text`, `event_date`, `event_time`, `lineup`,
`dress_code`, `ticket_note`, `event_url`, and `image_count`.

For `preview_matches` the builder never receives the approved field text. It writes the whole object with an empty
text string and reports `prefix_bytes` ending right after the opening quote of the text value and `suffix_bytes`
starting at its closing quote. In the buffer the prefix is followed immediately by the suffix. A later caller
splices the field text bytes encoded as `json_string` (JSON string content without outer quotes) between them; the
prefix ends with the opening quote and the suffix starts with the closing quote. Every other question reports
`suffix_bytes = 0` and the whole object in the prefix.

## Limits and refusals

| Limit | Value |
|---|---|
| Region | `x + w <= 1280`, `y + h <= 800`, `w >= 1`, `h >= 1` |
| Label | `1..64` bytes of valid UTF-8 |
| Field code | `1..10` |
| Step ids | `1..64` ids, count `1..64`, each id `1..64` |
| Output buffer | `capacity >= prefix_bytes + suffix_bytes`; on success the object has no terminator at `capacity` |

On every refusal both reported lengths are `0`.

| Code | Value | Refusal |
|---|---|---|
| `VERIFY_QUESTION_OK` | 0 | Object written |
| `VERIFY_QUESTION_UNKNOWN_QUESTION` | 1 | Question id outside `1..8` |
| `VERIFY_QUESTION_BAD_REGION` | 2 | Null, empty, or outside the `1280x800` frame |
| `VERIFY_QUESTION_BAD_TARGET` | 3 | Wrong or missing target, extra target member, bad step id, or missing step list |
| `VERIFY_QUESTION_LABEL_TOO_LONG` | 4 | Label over `64` bytes |
| `VERIFY_QUESTION_UNKNOWN_FIELD` | 5 | Field code outside `1..10` |
| `VERIFY_QUESTION_TOO_MANY_STEPS` | 6 | More than `64` step ids |
| `VERIFY_QUESTION_OUTPUT_TOO_SMALL` | 7 | Capacity under the needed bytes |
| `VERIFY_QUESTION_BAD_LABEL` | 8 | Label bytes are not valid UTF-8 |
| `VERIFY_QUESTION_BAD_ARG` | 9 | Null output pointer, or null buffer with positive capacity |

## Fixed rule sentences

All sentences live in one table in `src/verify_question_table.c`.

- `session_alive`:
  Answer the session_alive question with one JSON object {"answer":"yes"} or {"answer":"no"} and nothing else.
- `no_blocker`:
  Answer the no_blocker question with one JSON object {"answer":"yes"} or {"answer":"no"} and nothing else.
- `screen_matches`:
  Answer the screen_matches question with one JSON object {"answer":"yes"} or {"answer":"no"} and nothing else.
- `locate_control`:
  Answer the locate_control question with one JSON object {"answer":"point","x":<x>,"y":<y>} and nothing else.
- `preview_matches`:
  Answer the preview_matches question with one JSON object {"answer":"yes"} or {"answer":"no"} and nothing else.
- `submit_ready`:
  Answer the submit_ready question with one JSON object {"answer":"yes"} or {"answer":"no"} and nothing else.
- `readback_outcome`:
  Answer the readback_outcome question with one JSON object {"answer":"present"}, {"answer":"absent"} or {"answer":"ambiguous"} and nothing else.
- `choose_next_step`:
  Answer the choose_next_step question with one JSON object {"answer":"step","id":<id>} using only a listed step id and nothing else.

## Files

| File | Content |
|---|---|
| `verify_question.h` | Public result codes, target and output types, `verify_question_build` |
| `src/verify_question_table.c` | Question faces, answer name lists, fixed rule sentence table, field code names |
| `src/verify_question_build.c` | Validation, exact length measurement, JSON writing, buffer limit handling |
| `tests/verify_question_object_test.c` | Whole objects, preview prefix and suffix, hostile label and spliced text, field codes, limits |
| `tests/verify_question_refuse_test.c` | Every refusal and its result code |
| `tests/verify_question_fuzz.c` | Fuzz target over question id and target bytes |
