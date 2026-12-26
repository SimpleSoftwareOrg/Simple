# lib/fmt/appwire

The lines between a simulated app and the program that uses it. One word, its arguments with one space between them, a
line feed. Pure: no input or output, no memory of its own. This text is the contract for both sides.

- `appwire_read` reads one line, with its line feed, for one side. The parts of the record point into the text that was
  read, so the text must stay. A refusal gives a reason, and the record is then empty.
- `appwire_write` adds one line to a buffer. It reads the line back before it says yes, so it writes nothing that the
  other side would refuse. A field that the kind does not use must be 0 or empty. On false the buffer is as it was.
- `appwire_reason_text` gives a reason in words.

## To the app

| Line | Meaning | Fields | Limits |
|---|---|---|---|
| `open SEED` | a new run; one seed always gives the same run | `number` | 0 to 9007199254740991 |
| `load FILE` | start from a stored event file | `text` | 1 to 1,024 bytes without a space |
| `start` | start the app, also after a crash | | |
| `user N` | person N opens the screen | `user` | 1 to 4 |
| `leave N` | person N closes it | `user` | 1 to 4 |
| `say N MESSAGE` | a message from the screen of person N | `user`, `text` | 1 to 16,384 bytes |
| `wait MS` | let the app run for so long | `number` | 0 to 86,400,000, one day |
| `outside KIND COUNT MS` | spoil answers from outside | `word`, `count`, `number` | a word; 1 to 1,024; as `wait` |
| `again` | the last message from outside once more | | |
| `crash`, `crash STEP` | end the app now, or at a file step | `number`, 0 is now | 1 to 9007199254740991; `crash 0` is refused |
| `wall SECONDS` | set the time of day, seconds since 1970 | `number` | 0 to 253402300799, the end of the year 9999 |
| `judge` | ask the slow judges | | |
| `end` | the run is over | | |

## From the app

| Line | Meaning | Fields | Limits |
|---|---|---|---|
| `out N MESSAGE` | a message to the screen of person N | `user`, `text` | 1 to 65,536 bytes |
| `seen WORD NUMBER` | something for the map | `word`, `number` | a word; 0 to 9007199254740991 |
| `found RULE PLACE TEXT` | a rule is broken | `word`, `place`, `text` | two words; 1 to 1,024 bytes |
| `judged RULE COUNT` | how often a rule looked; 0: it never looked | `word`, `number` | as `seen` |
| `judged RULE unchecked` | a rule without a check | `word`, `unchecked` | |
| `stopped WHY` | the run cannot go on | `text` | 1 to 1,024 bytes |
| `done NUMBER` | the last line of every answer | `number` | as `open` |

The app answers each order with some lines and then `done` with the number of the order, counted from 1. So nobody reads
an old answer.

## The form

- **A word** is a small letter, then small letters, digits, `_` and `.`, at most 80 bytes. A rule of an app is
  `PART.rN`, such as `shop.payments.r1`; a rule of every app is its name. A place is such a word too: `record.4711`.
- **A number** has digits only: no sign, and no 0 in front but `0` itself. The largest one, 9007199254740991, is the
  largest that JavaScript holds exactly. Whoever sends a digest of 64 bits cuts it to its lowest 53.
- **MESSAGE, TEXT and WHY** are the rest of the line after one space, unchanged: every further space belongs to them,
  also at the start and at the end. Nobody looks whether a message is JSON or UTF-8.
- Bytes 0 to 31 are refused everywhere. Byte 127 is refused too, but not in a message, because JSON allows it there.
- Every other argument ends at the next space or at the line feed. An argument without a byte is missing, as in `user `,
  `crash ` and, with two spaces, `user  1`. Whatever follows the last argument is one too many, also a single space:
  `user 1 `, `start `.
- A buffer needs one byte more than the longest line: `APPWIRE_ORDER_BYTES` (16,391) to the app, `APPWIRE_ANSWER_BYTES`
  (65,543) from it.
- `a2uiwire` counts the line feed of a message to the screen, so its longest one has 65,535 bytes here. 65,536 are read
  too.

## Refusals

| Reason | When |
|---|---|
| `APPWIRE_NO_LINE_FEED` | the text does not end in a line feed |
| `APPWIRE_BAD_BYTE` | a control character, also a second line feed |
| `APPWIRE_UNKNOWN_WORD` | the first word is none of this side |
| `APPWIRE_MISSING` | an argument is missing or empty |
| `APPWIRE_TOO_MANY` | something follows the last argument |
| `APPWIRE_BAD_NUMBER` | not a number of the form above |
| `APPWIRE_OUT_OF_RANGE` | a number below or above its limits |
| `APPWIRE_BAD_WORD` | not a word of the form above |
| `APPWIRE_TOO_LONG` | a word, a text or a message above its limit |

## A session

`>` marks a line to the app, `<` one from it; the mark and its space are not sent.

```session
> open 7
< done 1
> start
< seen ui.closed 1
< done 2
> user 1
< out 1 {"version":"1.0","createSurface":{"surfaceId":"main","catalogId":"basic"}}
< done 3
> say 1 {"version":"1.0","action":{"name":"add","surfaceId":"main","sourceComponentId":"add","timestamp":"t","context":{}}}
< done 4
> outside late 1 8000
< done 5
> wait 1000
< seen order.placed 1
< seen screen 5120398876123
< out 1 {"version":"1.0","updateDataModel":{"surfaceId":"main","path":"/orders","value":1}}
< done 6
> crash 12
< done 7
> start
< done 8
> judge
< found shop.payments.r1 record.4711 The payments of an order never exceed its price.
< done 9
> end
< judged never_quiet 6
< judged shop.payments.r1 2
< judged shop.payments.r2 unchecked
< done 10
```

## Tests

- `appwire_lines_test`: every kind of line both ways, the limits, buffers that are too small, records that no line can hold.
- `appwire_refusal_test`: each reason, and the empty record after it.
- `appwire_session_test`: the session above, read from this file.
- `appwire_fuzz`: made-up lines and records; what is accepted is written back to the same bytes.
