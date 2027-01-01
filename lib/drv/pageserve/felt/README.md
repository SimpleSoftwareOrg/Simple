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

`pageserve_felt_links` adds what the request header `Felt-Links` tells to taps that are read already: for each tap of `Felt`, in the same order, six whole numbers
parted by `.`, the taps parted by `,`:

`rest.heard.heard.taken.given.acted`

| Field | What it says |
|---|---|
| `rest` | from the last finger that was lifted (or the load of the page) until this one came down |
| `heard` | from the browser's own time of the finger until the page heard of it: down, and up |
| `taken`, `given`, `acted` | from the finger lifted until the renderer read it, until its action went out, and until the page heard of the action |

0 says that it is not known. They are a header of their own so that no order of the programs costs a report: a program from before passes the header over and counts every
tap, and a page from before sends none. One wrong sign, or another number of taps than in `Felt`, and all links are 0; the taps count. In the row they are
`links_ms`, from byte 68 (`timetap_link` names them).

`pageserve_given.h` holds the last 1,024 numbers that were given out, each with the person who got it. `pageserve_given_own` writes 0 for each number of
a tap that this person did not get or that is no longer held.
