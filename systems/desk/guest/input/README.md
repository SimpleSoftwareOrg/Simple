# desk guest input module

Pure event-sourced module turning move, click, type, and key intents into timed single-step driver requests.
Holds no writable static data, performs no I/O, and reads no clock or random source.

## Behaviour

- **Pointer moves:** `guest.input_move_wanted` plans a quadratic Bezier path from the last pointer position to
  the target inside the framebuffer set by `guest.input_frame_set`, clamped to 1..16 move events.
  It carries no button or flags field and emits only `guest.input_pointer_move`, never a button or key event.
- **Pointer clicks:** `guest.input_click_wanted` plans the same bounded Bezier path (1..16 moves), followed by
  button down (`pressed = 1`) and button up (`pressed = 0`).
- **Typing:** `guest.input_type_wanted` decodes strict UTF-8 (1..2048 bytes) and emits key press/release events.
  US layout printable ASCII (plus `\n`, `\t`) maps directly with Shift where required.
  Non-ASCII code points use the guest input method sequence: `Ctrl+Shift+U`, minimal lowercase hex digits,
  `Enter`. An event tail over 2,048 bytes or a `text_bytes` value that differs from the tail length is rejected by
  the event layout (`EVTEST_INVALID`) before this module runs, with no output and no state change. Empty text,
  invalid UTF-8, and control bytes other than `\n` and `\t` emit `guest.input_refused` (`GUEST_REFUSE_BAD_TEXT`, 5).
- **Refused chords:** `guest.input_key_wanted` allows only the closed `key_name` set: `Enter`, `Tab`, `Shift+Tab`,
  `Escape`, `Backspace`, `ArrowDown`, `ArrowUp`, and `Space`. It refuses `Ctrl`, `Alt`, and `Super` modifiers,
  `F1..F12`, `Super`, and `Shift` with any key other than `Tab` (`GUEST_REFUSE_CHORD`, 2), including all developer
  tools, address bar, reload, quit, new tab/window, close, downloads/history, view source, print/save, and
  window/terminal switching chords. Any other key code, including unlisted keys and bad modifier bits, is refused
  with `GUEST_REFUSE_BAD_KEY` (3).
- **Pacing:** delays in microseconds come from a `splitmix64` generator seeded by `guest.input_seed_set`.
  Move delays: 4,000..18,000 us. Button delays: 25,000..90,000 us. Key delays: 20,000..85,000 us.
- **Caps:** `guest.input_caps_set` sets `actions_per_run`, `runs_per_day`, and `submits_per_site_per_day`
  (strict once set). At most 32 distinct sites are tracked per day. The day comes from `head->time_us` (floor
  division by 86,400,000,000 us). Until `guest.input_caps_set` arrives, no cap applies. Past a cap, intents
  emit `guest.input_refused` until a new run or day.
  - `actions_per_run` counts accepted intents (`move`, `click`, `type`, `key`): one per intent, regardless of
    how many Bezier points or key packets are emitted, and not decremented on `guest.input_failed`.
  - `runs_per_day` counts accepted `guest.input_run_started` events per UTC day.
  - `submits_per_site_per_day` counts accepted `click` or `key` intents carrying `GUEST_INPUT_FLAG_SUBMIT` per
    site per UTC day (fail-closed: kept on `guest.input_failed`). `move` has no `flags` or `button` field, so a
    `move` counts as one action/movement intent and never as a click, submit, or site entry.
  - No separate click-only or move-only counter exists in `guest.input`.
- **Single in-flight intent:** one request is emitted per intent/acknowledgement (`guest.input_sent`).
  A second intent while active emits `guest.input_refused` (`GUEST_REFUSE_BUSY`).
  `guest.input_failed` matching the in-flight `request_id` emits `guest.input_refused` (`GUEST_REFUSE_DRIVER`)
  and clears the intent.

## Failure reasons

`BUSY` (1), `CHORD` (2), `BAD_KEY` (3), `BAD_BUTTON` (4), `BAD_TEXT` (5), `NO_FRAME` (6), `BOUNDS` (7),
`DRIVER` (8), `CAP_ACTIONS` (9), `CAP_RUNS` (10), `CAP_SUBMITS` (11), `CAP_SITES` (12).

## Tests

- `tests/input_pointer_test.c`, `tests/input_typing_test.c`, `tests/input_chords_test.c`, `tests/input_caps_test.c`,
  `tests/input_replay_test.c`: baseline pointer, typing, chord, cap and replay behaviour.
- `tests/input_audit_pointer_test.c`: bounds edges, zero frame dimensions, every click button, and busy refusals.
- `tests/input_audit_keys_test.c`: the closed key set, playbook refused chords, unlisted keys, and bad keys.
- `tests/input_audit_text_test.c`: text byte limits, length mismatch, refused bytes, invalid UTF-8, and special keys.
- `tests/input_audit_blob_test.c`: blob type validation boundaries and refusal details.
- `tests/input_audit_caps_test.c`: actions, runs, submits and sites caps at the value and one past.
- `tests/input_audit_driver_test.c`: driver failure mid-sequence, cleared pending state, and stale acknowledgements.
- `tests/input_fuzz.c`: fuzz target covering intents, controls, type length mismatches, and blob type requests.
