# desk guest gate module

Pure fail-closed gate between `guest.input` and the external monitor driver entries.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- Folds `guest.console_locked` (`locked = 1`, forgets what was held), `guest.console_unlocked` (`locked = 0`),
  `guest.driver_key` (tracks the held modifiers `held_mods`, and right Alt in `alt_right`), `guest.input_failed`
  (forgets on non-chord errors), and `guest.input_run_started` (forgets).
- Handles `guest.input_pointer_move`, `guest.input_button`, and `guest.input_key`:
  - While locked (`locked != 0`), emits `guest.input_failed` with `error_code = 1`
    (`GUEST_GATE_ERR_LOCKED`) and forwards nothing.
  - On `guest.input_key` press (`pressed != 0`), refuses `Super`, `F1..F12`, keys outside `1..57` other
    than those named below, and `Shift` with any key other than `Tab` or printable ASCII `1..47`,
    emitting `guest.input_failed` with `error_code = 2` (`GUEST_GATE_ERR_CHORD`).
  - Right Alt passes with at most `Shift` held. While it is held, only `Shift` and the keys of the guest's
    layout pass (`systems/desk/shared/key_plan`).
  - `Ctrl` passes only when no modifier is held. While it is held only `Shift` passes, and `U` only with both:
    the start of a character typed by its number. Every other use of `Ctrl` is refused.
  - `Alt` passes only when no modifier is held. While it is held only `Home` passes: `Alt+Home` brings up the
    browser's start page. `Home` passes in no other way.
  - Releases (`pressed == 0`) are always forwarded when unlocked.
- The composition root sets the initial state to `{.locked = 1}` so no driver input leaves before
  `console_lock` unlocks the console after a passed landmark check.

## Launch arguments

`guest_gate_launch_arguments` forwards a guest launch settings value to the `guest_launch` helper and returns
its status, argument count and packed argument bytes. Validation, limits, failure codes and the exact list are
the helper's (`../guest_launch/README.md`); the public header includes the helper header for its types and codes.

## Limits

- State size: 8 bytes (`guest_gate_state`).
- Zero-initialized `guest_gate_state` starts unlocked only in standalone tests that do not pass an
  initial state; `guest_gate_is_locked(NULL)` returns true.
