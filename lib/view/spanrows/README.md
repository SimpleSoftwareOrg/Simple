# `spanrows`: a trace or a night as rows and bars

The steps of one tap, or the work of one night, become the rows that JUI's `Spans` draws: what was caused stands below its cause, a fault
keeps a row of its own, many short steps become one row, and the chain that took the most time is marked.

`spanrows_look(spans, room, rows)` fills `rows`. It is pure: memory and names belong to the caller, and the rows point to the same names. The room
has 655,424 bytes, the rows 12,840; neither belongs on a stack. At most 8,192 spans go in and at most 200 rows come out. **One row has one
bar**, from `start` to `end`.

A span has a key (not 0), the key of its cause (0: nothing caused it), start and end in microseconds, a name and a result. The end of a
running span is not read; it lasts until `now_us`. Children stand in the order of their start, equal starts in the order of the input.

A tap of nine steps, times in milliseconds:

| Level | Name | From | To | Marks |
|---|---|---|---|---|
| 0 | tap | 0 | 142 | slowest |
| 1 | first reaction | 0.1 | 16.1 | |
| 1 | answer | 16.1 | 128 | slowest |
| 2 | network | 16.1 | 40.1 | moved |
| 2 | server | 30 | 112 | slowest |
| 3 | waiting | 31 | 33 | |
| 3 | orders.add | 33 | 111 | slowest |
| 4 | store (fault) | 40 | 105 | slowest |
| 1 | drawn | 128 | 142 | |

## Marks

| Mark | Meaning |
|---|---|
| `CAUSE_NOT_KNOWN` | its cause is not among the spans; it stands at the top level |
| `RING` | the causes run in a ring; this span of it began first and stands at the top level, the others below it. `rings` counts them |
| `MOVED` | its clock said that it began before its cause; it is drawn at the start of the cause, and its length is as measured |
| `SLOWEST` | on the slowest chain |
| `JOINED` | the row stands for several spans |
| `LONG_TOO` | at least one span of a joined row has 1 % of the whole or more |

In a joined row a mark means "at least one of them".

**The slowest chain** goes from the top level down. At each level it takes the one step that covers the most time, from its own start to the
latest end of what it caused; on a tie the first. Waiting in between counts, nested time counts once.

## Joining

Up to 200 spans stand as they are. When there are more, spans below the same cause are joined, in the place of the first of them:

1. Spans shorter than 1 % of the whole. A fault is never joined, nor is a step with a fault or a longer step somewhere below it.
2. When that is not enough, also longer spans that are not on the slowest chain.
3. What then still has no place is counted in `left_out`, faults also in `faults_left_out`.

A joined span takes everything below it along. `sum_us` of a joined row adds the length of every span in it, so steps inside each other count
twice; it stops at the largest number. `spanrows_words` writes `38 short steps, 12 ms`, or `38 steps, 4.98 s` with `LONG_TOO`, and the name for
a row of one span. `spanrows_time` cuts and never rounds.

## Units

- Up to ten minutes: microseconds, and the first start is 0.
- Longer: whole seconds, rounded down (`until` up). Nothing is subtracted, so a time of day stays one. The caller moves UTC to local time
  before; a value over 86,400 is the next day. `sum_us` stays exact.

## Refusals

A refused trace has no rows. The answer names the first span at fault by its place in the input.

| Answer | Why |
|---|---|
| `TOO_MANY` | more than 8,192 spans; `span` is their number |
| `NO_KEY`, `KEY_TWICE` | a key is 0, or was there before |
| `BACKWARDS` | the end is before the start |
| `BAD_TIME` | a time is over 2^53 - 1; for `now_us`, `span` is the number of spans |
| `BAD_RESULT` | an unknown result |

Not here: collecting spans, rights to their contents, drawing and colours.
