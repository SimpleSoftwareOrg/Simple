# guestmon: the machine-monitor driver

`lib/drv/guestmon` is a generic `drv` of `lib/drv/loop` that drives a virtual machine monitor over `lib/io/qmp` (`qmp_port`).
It makes no policy decisions and parses nothing beyond line framing and top-level QMP message and `id` fields.
It uses caller-provided static storage only, allocates nothing, and never repeats or queues input requests.

| File | Concern |
|---|---|
| `guestmon.h` | public types, closed 65-key enum, limits, `guestmon_init`, `guestmon_driver`, accessors |
| `src/guestmon_tables.c` | closed key table, button mapping, back-off table, screenshot names, path checks |
| `src/guestmon_init.c` | configuration checks, leftover screenshot sweep at start, driver vtable, accessors |
| `src/guestmon_emit.c` | `drv_inlet` push with hold and bounded 16-entry pending ring |
| `src/guestmon_take.c` | request validation, down/busy checks, command encoding, single in-flight slot |
| `src/guestmon_release.c` | everything up: the pointer to the neutral place, then all keys and buttons in parts |
| `src/guestmon_shot.c` | screenshot read with size bound, `blobs_put` hand-off, file removal |
| `src/guestmon_session.c` | handshake, bounded read/write loops, timeouts, back-off, VM lifecycle events |

## Session and failure rules

- Startup state is `GUESTMON_ST_DOWN`. The first turn connects immediately.
- Handshake sequence: connect, read `QMP` greeting, send `qmp_capabilities` with a command `id`, wait for its matching `return`.
- Only in `GUESTMON_ST_READY` are requests accepted; requests arriving while down answer `guestmon.failed` with `GUESTMON_FAIL_DOWN` (1).
- At most one command may be in flight; a second request while active answers `guestmon.failed` with `GUESTMON_FAIL_BUSY` (2).
- Every failure or closed socket closes the port, aborts any active request with `guestmon.failed`, emits one `guestmon.down` per down episode,
  and reconnects using the pinned back-off schedule: `250, 500, 1000, 2000, 4000, 8000, 16000, 30000` ms (capped at 30 s, reset on `guestmon.up`).
- Default per-request and handshake timeout is `5000` ms (`GUESTMON_TIMEOUT_DEFAULT_MS`), configurable within `100..60000` ms.
- On timeout after a full command line was sent, the driver emits `GUESTMON_FAIL_TIMEOUT` (3), keeps the session ready, and ignores and counts any
  later reply for that `id` in `late_replies`. On timeout mid-write, the driver closes and goes down.
- Lines longer than `GUESTMON_LINE_CAP` (1024 bytes) are refused by the client (`QMP_IO_TOO_LONG`); the driver goes down with `GUESTMON_DOWN_TOO_LONG` (4)
  and reconnects without half-parsing.
- Deliveries with `again` set are ignored so replay and crash recovery never resend input.
- Asynchronous events are counted by kind; `STOP`, `SHUTDOWN`, and `RESET` each emit one `guestmon.vm_event`.

## Everything up

`guestmon.release` is one request with one answer and several commands, one in flight at a time:

1. The pointer goes to the neutral place, `32511, 32357` (`1270, 790` on the desk's 1280x800 screen, the lower right corner).
   A button that is still down comes up there and not on what it was pressed on.
2. Every key of the closed table and every button goes up, 16 to a command, `GUESTMON_RELEASE_GAP_MS` (20 ms) apart.
   Nothing is ever pressed by it. With `keep_space` 1 the space bar is left out.

A refused command fails the whole request; the next `guestmon.release` begins again with the pointer.

## Screenshot handling

- The driver chooses every filename itself: `shot-<16 lower hex>.png` (25 bytes) from a monotonic counter, placed under `shots_dir`.
- No path or filename field exists in `guestmon.screendump`.
- The folder is one in which somebody else writes: the monitor's program puts the file there, and it may have been taken over. So the driver does not
  read through the ordinary file port. It uses `shots_reader` (`lib/base/ports/foreign.h`), a type of its own.
- `read_once` opens the name once, follows no link, does not wait at a named pipe, looks at the opened file and reads from that same descriptor.
  It takes only a regular file with exactly one name, up to `GUESTMON_SHOT_MAX_BYTES` (1,048,576 bytes, matching `lib/drv/blobs` `BLOBS_BYTES_MAX`).
- The bytes must begin as a PNG file of `shot_width` by `shot_height` (`lib/fmt/pngrows`). Only the head is checked here, not the whole picture.
- The file is removed in every case, and `blobs_put` stores it on the caller's `lib/drv/blobs` store. A refused file never leaves an older picture in its place.
- Answers: larger files `GUESTMON_FAIL_TOO_LARGE` (8); missing files `GUESTMON_FAIL_NO_FILE` (9); empty files, read errors, or `blobs_put` failures
  `GUESTMON_FAIL_BLOB` (10); a file that is not plain, no PNG, or of another size `GUESTMON_FAIL_NOT_PICTURE` (11).
- Leftover `shot-<16 lower hex>.png` files are removed at `guestmon_init`.

Note on image format and size cap: the driver asks the monitor for compressed PNG via the pinned command
`{"execute":"screendump","arguments":{"filename":"<path>","format":"png"},"id":<id>}\n` (pinned in `qmp_cmd_screendump_exact_bytes` and
`guestmon_screenshot_stored_in_blobs_and_removed`). At the desk's fixed `1280x800` framebuffer (`docs/posting/desk.md`), there are `1,024,000` pixels.
Uncompressed 24-bit RGB (PPM) is `3,072,000` bytes plus its header, which does not fit in `BLOBS_BYTES_MAX` (`1,048,576` bytes).
Compressed PNG lets typical browser and UI frames fit well under `1,048,576` bytes.
A worst-case incompressible or noisy `1280x800` frame can still exceed `1,048,576` bytes even as PNG; the driver removes the file and fails with
`GUESTMON_FAIL_TOO_LARGE` (8) rather than changing the blob store cap.
`systems/desk/guest/screen` allows metadata up to 16 MiB (`GUEST_SCREEN_MAX_BYTES`), while `lib/drv/blobs` caps each put at `1,048,576` bytes.

## Closed key table (1..65)

| Codes | Keys | QMP `qcode` names |
|---|---|---|
| `1..26` | `A..Z` | `"a"`..`"z"` |
| `27..36` | `0..9` | `"0"`..`"9"` |
| `37..48` | punctuation | `minus`, `equal`, `bracket_left`, `bracket_right`, `backslash`, `semicolon`, `apostrophe`, `grave_accent`, `comma`, `dot`, `slash`, `spc` |
| `49..53` | editing | `ret`, `tab`, `esc`, `backspace`, `delete` |
| `54..61` | navigation | `up`, `down`, `left`, `right`, `home`, `end`, `pgup`, `pgdn` |
| `62..65` | modifiers | `shift`, `ctrl`, `alt`, `alt_r` |

Keys outside `1..65` (including function keys and `super`) are rejected with `GUESTMON_FAIL_BAD_REQUEST` (4).
Buttons are `1` (`left`), `2` (`middle`), and `3` (`right`); all other values are rejected.

## Memory and step bounds

- `sizeof(guestmon)` is about 1,051,500 bytes (dominated by the 1 MiB screenshot read buffer), held statically by the caller.
- Per turn, the driver attempts at most `GUESTMON_WRITE_BUDGET` (16) non-blocking writes and `GUESTMON_READ_BUDGET` (16) line reads.
- `pending` holds up to 16 answers behind `drv_inlet`; excess answers increment `dropped_answers` (saturating).

## Desk binding map (for the later application)

`lib/drv/guestmon` has no dependency on `systems/`. The future `apps/desk` composition root binds these pairs:

| `guestmon` entry | `systems/desk/guest` entry | Note |
|---|---|---|
| `guestmon.pointer_move` | `guest.input_pointer_move` | Application scales `pos_x`, `pos_y` into `0..32767` |
| `guestmon.button` | `guest.input_button` | Same button values `1..3` and `pressed` `0..1` |
| `guestmon.key` | `guest.input_key` | Application maps `GUEST_KEY_*` to `GUESTMON_KEY_*` (note `51..65` differ; function keys and `SUPER` refused) |
| `guestmon.release` | none | The application sends it once at each start, before any other input |
| `guestmon.screendump` | `guest.screen_wanted` | Request counter carried in `request_num`; no path crosses |
| `guestmon.done` | `guest.input_sent` | `request_num` maps to `request_id` |
| `guestmon.shot_done` | `guest.screen_captured` | Carries `hash` and `byte_len`; application supplies configured display `width` and `height` |
| `guestmon.failed` | `guest.input_failed` or `guest.screen_failed` | Routed by originating request |
| `guestmon.up`, `guestmon.down`, `guestmon.vm_event` | desk run / stop control | Signals monitor loss, recovery, stop, shutdown, or reset |

## Tests

- `guestmon_session_test`: handshake, back-off schedule, down/busy requests, error return, timeout with ignored/counted late return, mid-request close
  without repeat, VM lifecycle events (`STOP`, `SHUTDOWN`, `RESET`, ignored unknown event), oversized line recovery.
- `guestmon_requests_test`: exact wire bytes for pointer move, left/middle/right button down/up, key down/up, closed 65-key table pin, bad requests,
  everything up (neutral place first, each key and button once, the space kept, a refusal on the way),
  init refusals.
- `guestmon_shot_test`: screenshot via `simfs` and `blobs_put`, too-large file, missing file, empty file, a text, another size, a file that is not plain,
  no older picture after a refusal, leftover file cleanup at start. The real files are in `lib/io/posix_fs/tests/foreign_real_test.c`.
- `guestmon_replay_test`: reopening and folding a stored log produces zero I/O on the scripted twin (and `again` redelivery is dropped).
- `guestmon_fuzz`: feeds arbitrary lines from the twin and checks that every request is answered exactly once, never two commands are in flight,
  and no command is sent while down.
