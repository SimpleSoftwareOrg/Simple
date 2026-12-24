# desk guest input module

Pure event-sourced module turning move, click, type, and key intents into timed single-step driver requests.
Holds no writable static data, performs no I/O, and reads no clock or random source.

## Behaviour

- **Pointer moves:** `guest.input_move_wanted` emits one straight `guest.input_pointer_move` to the target inside
  the framebuffer set by `guest.input_frame_set`. It carries no button or flags field and never emits a button or key
  event.
- **Pointer clicks:** `guest.input_click_wanted` emits one move to the target, then button down (`pressed = 1`) and
  button up (`pressed = 0`).
- **Typing:** `guest.input_type_wanted` decodes strict UTF-8 (1..2048 bytes) and emits the key press/release events
  of `systems/desk/shared/key_plan`: an ASCII key, the guest's right Alt layer, or Ctrl+Shift+U and the number.
  An event tail over 2,048 bytes or a `text_bytes` value that differs from the tail length is rejected by the event
  layout (`EVTEST_INVALID`) before this module runs, with no output and no state change. Empty text, invalid UTF-8,
  and control characters other than `\n` and `\t` emit `guest.input_refused` (`GUEST_REFUSE_BAD_TEXT`, 5).
- **Refused chords:** `guest.input_key_wanted` allows only the closed `key_name` set: `Enter`, `Tab`, `Shift+Tab`,
  `Escape`, `Backspace`, `ArrowDown`, `ArrowUp`, `Space`, and `Alt+Home`, the browser's start page, which no
  playbook can name. It refuses every other use of the `Ctrl`, `Alt`, and `Super` modifiers,
  `F1..F12`, `Super`, and `Shift` with any key other than `Tab` (`GUEST_REFUSE_CHORD`, 2), including all developer
  tools, address bar, reload, quit, new tab/window, close, downloads/history, view source, print/save, and
  window/terminal switching chords. Any other key code, including unlisted keys and bad modifier bits, is refused
  with `GUEST_REFUSE_BAD_KEY` (3).
- **Pacing:** fixed. Every pointer move and key event waits 20,000 us, every button event 40,000 us. A
  `guest.input_seed_set` is still taken, so that old logs replay, and changes nothing.
- **Caps:** `guest.input_caps_set` sets `actions_per_run`, `runs_per_day`, and `submits_per_site_per_day`
  (strict once set). At most 32 distinct sites are tracked per day. The day comes from `head->time_us` (floor
  division by 86,400,000,000 us). Until `guest.input_caps_set` arrives, no cap applies. Past a cap, intents
  emit `guest.input_refused` until a new run or day.
  - `actions_per_run` counts accepted intents (`move`, `click`, `type`, `key`): one per intent, regardless of
    how many key packets are emitted, and not decremented on `guest.input_failed`.
  - `runs_per_day` counts accepted `guest.input_run_started` events per UTC day.
  - `submits_per_site_per_day` counts accepted `click` or `key` intents carrying `GUEST_INPUT_FLAG_SUBMIT` per
    site per UTC day (fail-closed: kept on `guest.input_failed`). `move` has no `flags` or `button` field, so a
    `move` counts as one action/movement intent and never as a click, submit, or site entry.
  - No separate click-only or move-only counter exists in `guest.input`.
- **Single in-flight intent:** one request is emitted per intent/acknowledgement (`guest.input_sent`).
  A second intent while active emits `guest.input_refused` (`GUEST_REFUSE_BUSY`).
  `guest.input_failed` matching the in-flight `request_id` emits `guest.input_refused` (`GUEST_REFUSE_DRIVER`)
  and clears the intent.
- **Ends:** `guest.input_end_wanted` (the host sends it when a run ends or a page run wants everything released),
  `guest.console_locked`, `guest.console_unlocked`, `guest.monitor_down` and the start of the application end the
  intent that is under way. Nothing is emitted: whoever ended it says why. An answer to a part of an ended intent is
  ignored, and the next intent is accepted. The host lets go of keys and buttons and sends no part that was still
  waiting.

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
- `tests/input_ends_test.c`: every cause of an end in the middle of every intent, and late answers.
- `tests/input_fuzz.c`: fuzz target covering intents, controls, type length mismatches, and blob type requests.
