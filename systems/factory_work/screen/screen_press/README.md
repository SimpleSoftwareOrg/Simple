# screen.press

The pure module of the factory's skeleton screen (#280).

- Handler `ui.action`: decodes the line with `lib/fmt/a2uiwire`. For an action named `add` on surface
  `skeleton` from component `add_button` it emits `screen.pressed {conn, button 1}`. Any other line, or a
  line that does not decode, emits nothing. `context`, `timestamp` and `metadata` are ignored.
- Selector `screen.count` (`screen_count`, 24 bytes): `presses` (from `screen.pressed`), `opened` (from
  `ui.opened` or `ui.viewer`, one of them for each window) and `closed` (from `ui.closed`). Every count stops at its maximum.
- Look `screen_press_render` (`lib/view/uiscreens`): surface 0 is JUI's skeleton (a column of `Count: ${/count}`
  and an Add button) with `/count` = `presses`. No state draws count 0; state of another size is refused;
  surfaces 1 and up are absent.

`tests/skeleton.server.jsonl` and `tests/skeleton.client.jsonl` are byte copies of
`lib/view/a2ui/tests/skeleton.server.jsonl` and `lib/fmt/a2uiwire/tests/session.client.jsonl`, which match
JUI's stub server and skeleton script. `screen_look_test` pins both hashes and checks the look against them.
