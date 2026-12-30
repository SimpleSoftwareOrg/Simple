# lib/drv/pageserve/felt: the header in which a page tells how long its taps took

`pageserve_felt_read` turns the value of the request header `Felt` into rows for [`lib/io/reqtime`](../../../io/reqtime/README.md). It is pure:
text in, values out. One to four taps, parted by `,`. A tap is eleven whole numbers parted by `.`, without a leading 0:

`number.number.reacted.sent.answered.sent.answered.drawn.end.kind.missed`

| Field | What it says |
|---|---|
| `number` | the `Request-Number` of the answer; the second one when a press was followed by a look. 0: there was none |
| `reacted` | from the finger down to the first picture after it |
| `sent`, `answered` | from the finger lifted until the request left and until its answer was read whole, for each of the two |
| `drawn` | until the first picture that holds the answer. With an `end` other than 1: until it ended so, and the person waited at least so long |
| `end` | 1 drawn, 2 failed, 3 left for another tap, 4 the page was hidden |
| `kind` | 1 press, 2 go, 3 back, 4 next |
| `missed` | taps that the page left out before this one |

Times are milliseconds on the device's own clock, at most one hour. 0 says that it is not known. One wrong sign anywhere, or a fifth tap, and
nothing of the header counts; the request itself goes on as if it had none.

`pageserve_given.h` holds the last 1,024 numbers that were given out, each with the person who got it. `pageserve_given_own` writes 0 for each number of
a tap that this person did not get or that is no longer held.
