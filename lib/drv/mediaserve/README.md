# mediaserve: the /media handler

`lib/drv/mediaserve` (task F541b) answers `/media` on a listener of its own: the page, its script and the downloads of
media files and exports, and uploads. Uploads are off, and their addresses answer 404, until a program sets
`mserve_config.uploads`; the root sets it together with the media port when the program tells the fate of files. It decides nothing about access. It checks
the request and its Access token (`lib/drv/media`, with Front's code and settings), asks the subsystem named by
`mserve_kinds`, and does what the answer says. `lib/drv/root` links it; it listens once a
program binds `ROOT_DRIVER_MEDIA` and is started with `--media-port`.

| File | Concern |
|---|---|
| `src/mserve_port.c` | the configuration, the turn, the time limits |
| `src/mserve_slots.c` | the 4 connections |
| `src/mserve_request.c` | reading and checking a request, choosing what answers it |
| `src/mserve_events.c` | the events out and in |
| `src/mserve_body.c`, `src/mserve_json.c` | receiving a body; the two JSON bodies |
| `src/mserve_upload.c` | open, part and done: the checks before House is asked |
| `src/mserve_told.c` | what House answered to an upload, and what it is told |
| `src/mserve_keep.c` | storing, clearing, the hour limit and the sweep, a small step per turn |
| `src/mserve_stream.c` | a file, part by part |
| `src/mserve_answer.c` | heads, refusals and writing |

## A download

1. The head is read (10 s) and checked. Until the token is valid there is no event and nothing is logged.
2. With a running permit for this email and file (`lib/drv/mediabook`) the answer starts at once. An export and an original
   never use a running permit, so House decides and records every download. Otherwise the counts per person are checked (429) and `upload.asked`
   goes out with the email as text.
3. `upload.serve` opens a permit and starts the answer, `upload.answer` refuses. Every no is the same 404; another status from
   House (409 for an export that is not there now) goes to the client as it is.
4. Each part is read whole and its hash checked before a byte of it is sent. A missing or changed first part is a 404; later
   it ends the connection, so the client sees fewer bytes than announced.
5. Before each chunk the permit is checked again: after `upload.revoked`, or 10 minutes, the connection is closed.
6. A permit that ended gives exactly one `upload.sent`, kept until the host has taken it.

## An upload

| Request | Body | Answer 200 |
|---|---|---|
| `POST /media/open` | `{"kind":"image"\|"video","bytes":N,"scope":"staff"\|"owners"\|"case","case":N}`; `case` may be missing; an unknown or repeated name is a 400 | `{"upload":N,"parts":P,"part_bytes":1048576}` |
| `PUT /media/<upload>/<part>` | the bytes; every part 1,048,576, the last one the rest | `{"part":N}` |
| `POST /media/<upload>/done` | `{}` | `{"media":N}` |

1. Open: `upload.asked`. House gives the number, the store sets the room aside. No room is told to House (`upload.finished`),
   and its answer goes to the client.
2. Parts make no event. The token, the email and the number must be those of the opening; anything else is a 404.
3. Done: `upload.asked` again, then the parts are stored one per turn under their hashes, then `upload.finished` with the
   hashes, and only House's second yes gives the client its 200. An upload is either recorded with all its files or not at all.
4. A no, or three refused steps in a row, takes away the files this upload added, one per turn. A file that was there before,
   that a record uses, or that another upload is finishing stays. A file the disk does not let go,
   or one that another upload was finishing, goes on a list of 256 and is looked at again after a minute, until it is gone
   or used; the upload itself ends, with its parts and its room. Only while the list is full does an upload wait in its
   place, without parts and room.
5. A client that leaves during done does not stop it: the file may be recorded without the client knowing. Asking again gives
   409 while it runs and 404 afterwards.
6. An upload not finished an hour after its opening, or whose client left before the number came, ends as `CUT`. A restart
   drops every open upload with its parts; House ends them on its side too. An in-process restart moves `STORING`, `TELLING`
   and `WAITING` rows to `CLEARING` so fate decides at once: `USED` stays, `ERASED` goes, and `UNKNOWN` goes only if that
   row added it and no other active row holds it; an unexpected fate keeps the file owed. Without a restart, a finished
   upload that House has not answered for an hour gives its place back and leaves its files: nothing proves that the record will
   not come. The root counts them at the next start.

## Erased files

House tells the fate of a hash (`mserve_config.fate`): 0 unknown, 1 used, 2 only erased items have it. A pass over the store
removes the files with fate 2, at most 8 and 256 names a turn, asking right before each. There is one pass at every start and
one after each `upload.sweep`. A file the disk does not let go does not end the pass; such a pass, or
one whose listing failed, starts anew after an hour; one put off because another list failed earlier in the turn retries
after a minute. Owed files are checked each minute and the hourly whole pass runs each
hour on separate timers, so neither moves the other; a healthy store with files runs one pass an hour (one page of up to
256 names per turn plus the trailing empty page), no more. `mserve_owed` counts the files of both kinds that the disk did not
let go (or that got an unexpected fate); a listing is no file. Files with fate 0 are never removed by a sweep; the root counts
them at the start. Without the function nothing is removed, and uploads cannot be switched on. A monotonic clock standing
still or at its maximum only delays retries and hourly passes; a clock set back restarts future timers from now.

When the application is exchanged while the program runs, an answer in work and an open upload are finished first. Permits are left
behind on purpose: the next application asks again who may read. So is the list of files that could not be removed yet, as at a start
of the program, and it does not hold the exchange.

## Conditions for switching it on

The port options are the only switch: uploads go on and off with the listener. Tick a condition here when it holds.

**Stage 1:** the port options are set, and only the owner and one person they choose know about it, with a made-up case.

- [x] The page is live, with viewing inside the page (House lane).
- [x] The time limits and the connection share (#201) are live.
- [x] Pictures and videos are sent `inline`, exports as a download, live.
- [x] The page opens after the sign-in page (`cross-site`), live.
- [x] The root asks House for the fate of a file (`mserve_config.fate`), live: without it uploads cannot start.
- [x] File type 7 (`.mov`) is known to the handler and to House.
- [x] Uploads are tied to the port in the root, live.
- [x] The version before the live one has the page and viewing, type 7 and the question to House as well. One without the page
      refuses to start with the port options, and one without type 7 cannot read a log that holds a 7; either would make a
      rollback fail. It may lack uploads: their addresses then answer 404 after a rollback, and stored files are still served.
- [ ] The joint test passes on the live version (`apps/club/app/tests/club_files_test.c`), and the version before it reads a log
      with uploads in it.
- [x] A verified backup held a test file, and let it go after it was removed (the operator, 2026-12-16).
- [ ] The proxy passes `/media`, and the address shows the sign-in page to a new browser (the operator).
- [ ] No other owner and no shared case would let somebody else in (the operator).
- [ ] `get_case` shows nothing of an erased profile, live. The operator waits for this, or until then nobody erases a profile that
      has an outcome.
- [ ] The port options are set in one place that can be removed, and the journal says `serving media on` (the operator).

**Stage 2:** staff are given access to cases.

- [ ] The test on a real iPhone has passed: a photo, a `.mov`, a longer video with jumps and a pause (the owner).

**Switching off:** remove the port options and restart. The log stays readable, stored files stay where they are, and
the next start with the options serves them again. Files of a case erased meanwhile are removed at that start.

## Limits

| What | Limit | Then |
|---|---|---|
| Connections | 4, one request each | the next waits in the listener's queue |
| Connections of one person | 3 | 503 with `Retry-After: 2` |
| Events waiting in the host's inbox | 2, `upload.sent` first | the others wait in the handler |
| A question without an answer, or in a step that was refused | 10 s, or at once | 503 with `Retry-After: 2` |
| Permits and questions under way | 32 | 503 |
| A client that takes or sends nothing | 10 s | closed |
| One body | 2 minutes | closed |
| Open uploads | 16, 60 a person and hour | 503, 429 |
| Storing after done | 60 s | 503 to the client, the upload goes on |
| One answer | 10 minutes | closed |

The limits run on the monotonic clock. The loop's `away_ms` holds its own wait for the network as well as time lost in other
work. The handler never asks for a wait longer than 50 ms, so only what is above 50 ms in one turn is added to a client's limit.

A full inbox never stops the server: the handler pushes without `drv_inlet`, keeps what does not fit and tries again. With
little disk space left for the log, nothing is pushed.

## What the other side must do

- List `upload.asked`, `upload.sent` and `upload.finished` as outlets as well as inputs. The host hands a driver only outlets, and the handler
  counts a place in the inbox as free when it sees its event again. Otherwise it stops after two events.
- Answer in the step that takes `upload.asked`.
- Not be the last driver of the loop: the last one waits for the network, and this one only says when it wants its next turn
  (50 ms while nobody is connected, 10 ms with a connection, at once while it can send).

## Tests

`tests/porter*.c` is a stand-in: a small system that says yes or no, a client with a window that can close, and the signed
tokens of `lib/drv/media`'s kit. The tests cover whole files and ranges, every kind of no, revokes in the middle of a file,
the ends of a permit, full inboxes, low disk space, slow clients and restarts. `mserve_crash_test` lets the media disk and the
event log die at every step of done: afterwards the upload is recorded with all its files, or the client never got a 200.
