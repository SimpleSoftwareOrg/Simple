# tools/lake/usage/read

Reads one line of a Claude Code transcript, or of an event stream of Antigravity or OpenCode, and gives a `usage_answer` or a
`usage_limit` (`tools/lake/usage/record`). Pure: no files, no clock. No message text is kept: the parser's memory is cleared
after every line.

| Function | What |
|---|---|
| `usage_fields_read` | copies the values at a table of dotted paths (`message.usage.output_tokens`) out of one JSON line |
| `usage_time_read` | `2026-01-02T03:04:05.678Z` to milliseconds since 1970; only this form |
| `usage_reading_open` | begins a new file, with its model (may be empty) and its change time |
| `usage_claude_read`, `usage_agy_read`, `usage_opencode_read` | one line to a record |

## Fields

- Only the full path counts, never the last key. A value inside an array is never read, and a key that is empty or holds
  a dot matches no path.
- A path has at most `USAGE_PATH_BYTES` bytes, the line at most 128 open brackets.
- A text or number that is no printable ASCII or longer than 64 bytes is `USAGE_FIELD_OTHER`, as are `true`, `false` and
  arrays.
- A line that is not whole and valid JSON, or that holds one of the paths twice, is refused and all fields are missing.

## Lines of a transcript

| Kind | When |
|---|---|
| `USAGE_LINE_ANSWER` | type `assistant` with an id, a time, a model and usage |
| `USAGE_LINE_LIMIT` | a refused call (model `<synthetic>`) with `quotaLimits`: share unknown, flag `refused` |
| `USAGE_LINE_NOTHING` | any other line; a refused call without `quotaLimits` |
| `USAGE_LINE_ODD` | an answer or refusal that cannot be made into a record |
| `USAGE_LINE_MALFORMED` | not one whole JSON value |

`odd` is true for `USAGE_LINE_ODD` and for a record with a doubt. The doubts:

- The split of the cache writes is missing: the whole amount counts as a 5-minute write, the 1-hour write is unknown.
  When one half of the split is there, the other stays unknown.
- More thinking than output: all output counts as thinking.
- The output is missing, or a number is no whole number of 64 bits: unknown.

Text output is output minus thinking. When thinking is not reported it is unknown, and text holds all of the output. A
speed or service tier that is not `standard` joins the model name (`model+fast`, `model+fast+batch`). The account stays
empty: a transcript does not name it. `resetsAt` is in seconds, the record in milliseconds.

## Lines of an event stream

| | Antigravity | OpenCode |
|---|---|---|
| an answer | `step_update` in state `DONE` with usage, whatever its step type | `step_finish` with `part.tokens` |
| id | conversation, `/`, number of the step | `part.messageID` |
| model | of the last `init` line before it, else the one given with the file | the one given with the file |
| time | change time of the file, marked `file`: the lines hold no time | of the line |
| input | without cache reads already, nothing is subtracted | the same |
| cache writes | both unknown | one number: 0 means none of both, else it counts as 5-minute writes and the 1-hour writes are unknown |
| thinking | inside the output | beside the output |

A resumed conversation repeats its old steps under the same ids. The `result` line of Antigravity is a running total and is
left out. `init` lines hold no usage, so every line of such a file has to be read, from its start. The `cost` of OpenCode is
not used. Without a name, number of the step or time a line is odd.

A `usage_reading` has about 3 KB. It belongs into the static memory of a program, not on the stack.

## Tests

`usage_fields_read_test`, `usage_time_read_test`, `usage_claude_read_test`, `usage_streams_read_test`, and three
fuzz targets: a field is only set by a whole line, every record can be written, and a cut line gives no record.
