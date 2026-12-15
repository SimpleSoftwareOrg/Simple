# mediaserve: the /media handler

`lib/drv/mediaserve` (task F541b) answers `/media` on a listener of its own: the page, its script and the downloads of
media files and exports. Uploads are not in it yet: their addresses answer 404. It decides nothing about access. It checks
the request and its Access token (`lib/drv/media`, with Front's code and settings), asks the subsystem named by
`mserve_kinds`, and does what the answer says. `lib/drv/root` links it; it listens once a
program binds `ROOT_DRIVER_MEDIA` and is started with `--media-port`.

| File | Concern |
|---|---|
| `src/mserve_port.c` | the configuration, the turn, the time limits |
| `src/mserve_slots.c` | the 4 connections |
| `src/mserve_request.c` | reading and checking a request, choosing what answers it |
| `src/mserve_events.c` | the events out and in |
| `src/mserve_stream.c` | a file, part by part |
| `src/mserve_answer.c` | heads, refusals and writing |

## A download

1. The head is read (10 s) and checked. Until the token is valid there is no event and nothing is logged.
2. With a running permit for this email and file (`lib/drv/mediabook`) the answer starts at once. Otherwise the counts per
   person are checked (429) and `upload.asked` goes out with the email as text.
3. `upload.serve` opens a permit and starts the answer, `upload.answer` refuses. Every no is the same 404.
4. Each part is read whole and its hash checked before a byte of it is sent. A missing or changed first part is a 404; later
   it ends the connection, so the client sees fewer bytes than announced.
5. Before each chunk the permit is checked again: after `upload.revoked`, or 10 minutes, the connection is closed.
6. A permit that ended gives exactly one `upload.sent`, kept until the host has taken it.

## Limits

| What | Limit | Then |
|---|---|---|
| Connections | 4, one request each | the next waits in the listener's queue |
| Events waiting in the host's inbox | 2, `upload.sent` first | the others wait in the handler |
| A question without an answer, or in a step that was refused | 10 s, or at once | 503 with `Retry-After: 2` |
| Permits and questions under way | 32 | 503 |
| A client that takes nothing | 10 s | closed |
| One answer | 10 minutes | closed |

A full inbox never stops the server: the handler pushes without `drv_inlet`, keeps what does not fit and tries again. With
little disk space left for the log, nothing is pushed.

## What the other side must do

- List `upload.asked` and `upload.sent` as outlets as well as inputs. The host hands a driver only outlets, and the handler
  counts a place in the inbox as free when it sees its event again. Otherwise it stops after two events.
- Answer in the step that takes `upload.asked`.
- Not be the last driver of the loop: the last one waits for the network, and this one only says when it wants its next turn
  (50 ms while nobody is connected, 10 ms with a connection, at once while it can send).

## Tests

`tests/porter*.c` is a stand-in: a small system that says yes or no, a client with a window that can close, and the signed
tokens of `lib/drv/media`'s kit. The tests cover whole files and ranges, every kind of no, revokes in the middle of a file,
the ends of a permit, full inboxes, low disk space, slow clients and restarts.
