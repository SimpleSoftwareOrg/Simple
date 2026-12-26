# lib/fmt/verwire

The nine messages between an app and the process that checks a new version of it (the checker): bytes to messages and back.
Pure: no socket, no waiting, no allocation, no writable static data. What a verdict means is for the caller.

A message is at most 1 MiB, little-endian: a head of 24 bytes, a fixed part (the struct of `verwire.h`), then the tail.

| Head | Bytes | Content |
|---|---:|---|
| `length` | 4 | the whole message with its head |
| `type` | 2 | 1 to 9 |
| `zero` | 2 | 0 |
| `number` | 8 | a sequence number, or 0 where the type has none |
| `body_sum` | 4 | CRC-32C of all bytes behind the head |
| `head_sum` | 4 | CRC-32C of the 20 bytes before it, so a damaged length is seen after 24 bytes |

| Type | From | Fixed | Tail, bytes | `number` |
|---|---|---:|---|---|
| 1 `hello` | both | 72 | name of the system, 1 to 47: `a-z 0-9 _ .`, first a letter | 0 |
| 2 `feed` | app | 24 | none | of the first record that will come |
| 3 `step` | app | 0 | the records of the step, 1 to 1,048,552 | of its first record |
| 4 `closed` | app | 24 | none | 0 |
| 5 `ask` | app | 8 | the input record, 1 to 1,048,544 | the step will begin with it |
| 6 `answer` | checker | 24 | the records of the new version, 0 to 1,048,528 | of the question |
| 7 `differs` | checker | 24 | none | of the step |
| 8 `figures` | checker | 72 | none | 0 |
| 9 `bye` | both | 8 | none | 0 |

Which side may send what, and whether the contract number fits, is for the caller. The numbers of types, verdicts and
farewells never change their meaning; another form gets another contract number.

## Reading

The reader keeps nothing. The caller collects at most 1 MiB and hands all of it in again.

| State | The caller |
|---|---|
| `MORE` | collects until he has `bytes` bytes, the size of the whole message (24 while the head is not complete) |
| `READ` | uses the message, then takes `bytes` bytes off the front; more bytes behind them are the next message |
| `ENDED` | says bye if he can, and closes |

| Reason | When |
|---|---|
| `BAD_ARGUMENT` | no message, or a length without bytes |
| `CUT` | the stream is closed inside a message; closed between two messages is `MORE` |
| `TOO_LONG` | the head says more than 1 MiB |
| `UNKNOWN_TYPE` | not 1 to 9 |
| `BAD_LENGTH` | the length does not fit the type |
| `BAD_NUMBER` | a needed number is 0, or one is given where none belongs |
| `BAD_SUM` | one of the two sums is wrong |
| `BAD_VALUE` | a `zero` is not 0, or a name, verdict, farewell or `due` is not allowed |

The head is judged before the body is there. After everything but `READ` the message is all zeros. After a fault there is
no way to find the next message, on purpose. Only the part of `body` that belongs to the type is filled or written. The
tail points into the caller's bytes, and lies on 8 bytes when the message does. Not judged: digests, places, times, whether
the figures fit together, whether a tail holds good records.

## Writing

`verwire_write` gives the length, or 0 and leaves the buffer alone: no room, or a value the reader would refuse.
`verwire_bytes` gives the size before. 0 means the step does not fit: it is not sent, and sending begins again with `feed`.

## For the callers

- Steps are counted by their sequence number, not by messages. An answer may come too late; it is read like any other.
- `due` in an `answer`: a declared change had to show in this step and did not. It is 1 only with the verdict *same*. An
  answer *wanted*, *wrong*, *refused* or *not ready* has 0. *Refused* and *not ready* have no records.
- `figures`: `due`, `wanted` and `wrong` say how many of the `steps` were so; the rest was the same. `steps`, these three,
  `errors` and `processor_us` count since the last `figures` of this connection, so the reader adds them up. `memory_bytes`
  is that of now. Compare the three with what is left of `steps` before subtracting.

## Tests

| Test | Covers |
|---|---|
| `verwire_message_test` | every message there and back, whole and in pieces, the fixed bytes, the largest sizes |
| `verwire_refusal_test` | each flipped bit, each cut, each refused head and value |
| `verwire_fuzz` | any bytes as a stream, and any body with right sums |
