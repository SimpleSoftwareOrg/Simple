# desk guest input module

Pure event-sourced module turning click, type, and key intents into timed single-step driver requests.
Holds no writable static data, performs no I/O, and reads no clock or random source.

## Behaviour

- **Pointer paths:** `guest.input_click_wanted` plans a quadratic Bezier path from the last pointer position to the target.
  Intermediate points stay inside the framebuffer set by `guest.input_frame_set`, followed by button press and release.
  Path length is clamped to 1..16 move events.
- **Typing:** `guest.input_type_wanted` decodes strict UTF-8 (1..2048 bytes) and emits key press/release events.
  US layout printable ASCII (plus `\n`, `\t`) maps directly with Shift where required.
  Non-ASCII code points (such as Cyrillic) use the guest input method sequence: `Ctrl+Shift+U`, minimal lowercase hex digits, `Enter`.
- **Refused chords:** `guest.input_key_wanted` refuses developer tools (`F12`, `Ctrl+Shift+I`, `Ctrl+Shift+J`, `Ctrl+Shift+C`),
  address bar (`Ctrl+L`, `Alt+D`, `F6`), new tab/window (`Ctrl+T`, `Ctrl+N`, `Ctrl+Shift+N`), close (`Ctrl+W`, `Ctrl+Shift+W`, `Alt+F4`),
  downloads/history (`Ctrl+J`, `Ctrl+H`), view source (`Ctrl+U`, `Ctrl+Shift+U`), print/save (`Ctrl+P`, `Ctrl+S`), and window/terminal
  switching (`Alt+Tab`, `Ctrl+Alt+F1..F12`, `Ctrl+Alt+Delete`, `Super`).
- **Pacing:** delays in microseconds come from a `splitmix64` generator seeded by `guest.input_seed_set`.
  Move delays: 4,000..18,000 us. Button delays: 25,000..90,000 us. Key delays: 20,000..85,000 us.
- **Caps:** `guest.input_caps_set` sets `actions_per_run`, `runs_per_day`, and `submits_per_site_per_day` (strict once set).
  At most 32 distinct sites are tracked per day. The day comes from `head->time_us` (floor division by 86,400,000,000 us).
  Until `guest.input_caps_set` arrives, no cap applies. Past a cap, intents emit `guest.input_refused` until a new run or day.
- **Single in-flight intent:** one request is emitted per intent/acknowledgement (`guest.input_sent`).
  A second intent while active emits `guest.input_refused` (`GUEST_REFUSE_BUSY`).
  `guest.input_failed` matching the in-flight `request_id` emits `guest.input_refused` (`GUEST_REFUSE_DRIVER`) and clears the intent.

## Failure reasons

`BUSY` (1), `CHORD` (2), `BAD_KEY` (3), `BAD_BUTTON` (4), `BAD_TEXT` (5), `NO_FRAME` (6), `BOUNDS` (7), `DRIVER` (8),
`CAP_ACTIONS` (9), `CAP_RUNS` (10), `CAP_SUBMITS` (11), `CAP_SITES` (12).
