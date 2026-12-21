# desk guest screen module

Pure event-sourced module tracking display size, console lock state, frame capture lifecycle, and bounded frame history.
It never reads pixels, performs no I/O, reads no clock, and holds no writable static data.

## Behaviour

- **Display size:** `guest.screen_size_set` sets the fixed guest width and height (1..16384 each).
  Zero or oversized dimensions emit `guest.screen_refused` (`BAD_SIZE`, 9) and leave state unchanged.
- **Console lock:** `guest.console_locked` blocks captures; `guest.console_unlocked` lifts the lock.
  The landmark probe step (`GUEST_SCREEN_LANDMARK_STEP`) is captured while locked so the sign-in check can run.
- **Capture request:** `guest.screen_wanted` records the step number and `short_lived` flag (0 or 1).
  It is refused when locked (`LOCKED`, 1), when another capture is active (`BUSY`, 2), when no size is set (`NO_SIZE`, 3),
  or when `short_lived` is invalid (`BAD_FLAG`, 4).
- **Capture result:** `guest.screen_captured` carries the 32-byte SHA-256 blob hash, byte length, width, and height.
  No pixels and no file names appear in any event.
  If locked, mismatched against the fixed display size (`SIZE_MISMATCH`, 6), empty (`EMPTY`, 7), or over 16 MiB (`TOO_LARGE`, 8),
  it ends the capture with `guest.screen_refused` and stores no frame.
  Otherwise it emits one `guest.screen_frame` fact carrying frame sequence number, step, hash, byte length, size, and `short_lived`.
- **Driver failure:** `guest.screen_failed` ends the active capture with `guest.screen_refused` (`DRIVER`, 5) and stores no frame.
- **Unsolicited replies:** `guest.screen_captured` and `guest.screen_failed` received while no capture is active are ignored.
- **History and selectors:** `screen_state` keeps the last 64 frames in a ring buffer; older frames remain in the event log.
  `screen_frame_count` counts frames in the current run and resets on `guest.input_run_started` while frame sequence numbers stay monotonic.
  Selectors return the last frame, frame by age, capture-in-progress flag, console-lock flag, run frame count, and history count.
- **Coordinate mapping:** `screen_map_point` maps a point in a scaled frame back to guest coordinates by pixel-centre rounding:
  `floor(((2 * pos + 1) * guest_dim) / (2 * scaled_dim))`.
  It uses 64-bit shift-and-reduce arithmetic with no overflow for any `uint32_t` input and refuses zero sizes or out-of-range points.

## Failure reasons

`LOCKED` (1), `BUSY` (2), `NO_SIZE` (3), `BAD_FLAG` (4), `DRIVER` (5), `SIZE_MISMATCH` (6), `EMPTY` (7), `TOO_LARGE` (8), `BAD_SIZE` (9).
