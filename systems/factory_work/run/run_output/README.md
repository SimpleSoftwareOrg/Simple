# run.output

The third module of the `run` subsystem of the `factory` system (#293). It is pure: no I/O, no allocation. It keeps
an index of every run's stored output chunks and answers requests for a window of lines, reading at most two
blob windows per answer.

| Handles | Emits | Then |
|---|---|---|
| `proc.output_stored` | `run.output.dropped` (when the index is full), `run.output.indexed` | its folds keep the chunk's hash and line count |
| `run.output.wanted {run_id, first, count, stream, from_end}` | `run.output.read` (the request and the hashes of the two chunks it may read), or `run.output.window` at once for a run with no index | `run.output` handles the read |
| `run.output.read {run_id, first, count, stream, from_end, hashes}` | `run.output.window {run_id, first, total, kept_from, count, text_bytes, stream, status}` + the lines | the asker reads the lines |

Reads: `run.output` (its own selector) and `run.table` (from `run.keep`, for runs it no longer or never indexed).

## Counting

Each chunk is read once, when its `proc.output_stored` is handled: one blob window, its `\n` bytes counted, and
whether its last line is open (no `\n` at the end). The count is the event `run.output.indexed`; replay folds it and
reads no blob. A chunk whose blob cannot be read is indexed `missing`, with 0 lines.

## Lines

Lines are numbered from 0 per run and stream (1 stdout, 2 stderr). Line `n` starts right after the `n`-th `\n`. A
last line without `\n` is a line. `total` is the number of lines so far.

A request names `first` and `count` (1 to 48), or `from_end` for the last `count` lines. The answer's text is the
lines, each followed by `\n`; `count` says how many came.

| `status` | Meaning |
|---|---|
| 0 `whole` | every asked line, or every line there is; a run with no output answers `whole` with 0 lines |
| 1 `cut` | an answer reads at most two chunks: the one where line `first` starts and the next. The lines in them came; ask again from `first + count` |
| 2 `unknown` | the run is neither indexed nor known to `run.keep` |
| 3 `evicted` | `run.keep` knows the run had output, but its index was dropped |
| 4 `missing` | a chunk's blob could not be read |

## Cleaning

| Input | Output |
|---|---|
| invalid UTF-8 | U+FFFD for each maximal invalid part |
| control bytes 0x00 to 0x1F but tab, and 0x7F | U+FFFD |
| CR | dropped |
| terminal colour codes: ESC `[`, bytes 0x20 to 0x3F, a final byte 0x40 to 0x7E | **stripped** |
| ESC and one other printable byte | both dropped; longer sequences (OSC, charset) leave their other bytes as text |
| a line over 1,024 bytes | its first 1,024 bytes, never splitting a character, then `…` |
| a line a `cut` or `missing` stop ends early | its bytes so far, then `…` |

So an answer is at most 48 × (1,024 + 3 + 1) = 49,344 bytes of text, built in the module's scratch.

This answer is the one factory event that carries agent output (`docs/factory-events.md`, "No agent output in
events"): the screen asked for these lines, and every read is a stored event.

## Capacity

| What | Limit | Past it |
|---|---|---|
| runs indexed | 8 | the run indexed longest ago is dropped: `run.output.dropped {run, its lines, its chunks, stream 0, reason 1}` |
| chunks per run and stream | 48 (12 MiB at 256 KiB a chunk) | the stream's oldest chunk is dropped: `run.output.dropped {run, its lines, 1, stream, reason 2}`; `kept_from` rises, line numbers stay |

Only a run's own output is indexed: a run id with bit 62 (a clone or brief step) or bit 63 (a stop helper) set is
ignored, so steps never push a run out of the index.

Blobs are never deleted. The selector `run.output` is 31,120 bytes.

## Files

| File | What |
|---|---|
| `run_output.h` | the index, the cleaner, the selector functions |
| `src/run_output_text.c` | the line cleaner |
| `src/run_output_fold.c` | the index functions and the folds |
| `src/run_output_count.c` | `proc.output_stored`: counting and dropping |
| `src/run_output_read.c` | `run.output.wanted`: finding, reading and cleaning the lines |
| `src/run_output_glue.c` | the module's tables, thunks, read accessors and emits |
| `tests/output_bench.c` | a bench with `run.keep` and `run.output` and an in-memory blob store |

A system that runs `run.output` gives its subsystem a scratch of at least `RUN_OUTPUT_SCRATCH_BYTES` (49,344).
