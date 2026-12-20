# desk guest gate module

Pure fail-closed gate between `guest.input` and the external monitor driver entries.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- Folds `guest.console_locked` (`locked = 1`) and `guest.console_unlocked` (`locked = 0`).
- Handles `guest.input_pointer_move`, `guest.input_button`, and `guest.input_key`:
  - While unlocked (`locked == 0`), forwards the event unchanged as `guest.driver_pointer_move`,
    `guest.driver_button`, or `guest.driver_key`.
  - While locked (`locked != 0`), emits `guest.input_failed` with `error_code = 1`
    (`GUEST_GATE_ERR_LOCKED`) and forwards nothing.
- The composition root sets the initial state to `{.locked = 1}` so no driver input leaves before
  `console_lock` unlocks the console after a passed landmark check.

## Limits

- State size: 8 bytes (`guest_gate_state`).
- Zero-initialized `guest_gate_state` starts unlocked only in standalone tests that do not pass an
  initial state; `guest_gate_is_locked(NULL)` returns true.
