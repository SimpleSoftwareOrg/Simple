# lib/fmt/playbook

Pure parser, validator, canonical writer, and SHA-256 hasher for posting desk playbooks (`docs/posting/playbooks.md`).
No I/O, no allocation, and no writable static data.

## Interface

- `playbook_parse(text, out, err)`: parses and validates one playbook from `text` into caller-provided `out`.
  On refusal, zeroes `out`, fills `err` with a closed reason code, 1-based line, and 1-based column, and returns `err->reason`.
  Names, hosts, labels, and hashes are copied into fixed arrays so `text` may be dropped after parsing.
- `playbook_hash(text, out)`: writes the 32-byte SHA-256 digest of `text` as given using `lib/fmt/sha256`.
  Returns `false` if `out` is NULL or `text.ptr` is NULL with `text.len > 0`.
- `playbook_write(book, out)`: writes `book` in canonical text form to `core_buf_t`.
  Checks are emitted in canonical order (`hash`, `crop`, `model`).
  Re-parsing canonical output gives an equal struct, and canonical input writes back byte-identically.

## Format and Limits

Lines use LF endings only (`0x0A`).
Every byte inside a line must be printable ASCII (`0x20..0x7E`), with no CR, no tab, no blank lines, no comments,
no leading or trailing space, and single-space separators (only `control` trailing `label` may contain spaces).

Record order is fixed: `playbook`, 1..8 `host`, 1..8 `precond`, `landmark`, 1..64 `control`,
1..64 `screen` (each followed by 1..3 `check` lines), 1..64 `step`, `preview`, `gate`, 1..4 `readback`.

Grammar lines for crop checks and control crop references:
`check NAME crop X,Y,W,H <sha256hex> <tol> [<delta>]`
`control NAME X,Y,W,H <sha256hex>:<tol>[:<delta>] <qid> <label>`
An absent delta means `0`. An explicit `0` parses and is dropped by the canonical writer.
`<delta>` is a decimal `0..255` with no leading zero; the writer emits it only when non-zero.

| Item | Limit |
|---|---|
| Playbook file bytes | `1..32768` |
| Line length (excluding LF) | `1..160` |
| Format version | `1` |
| Frame size | `1280 x 800` |
| `host` records | `1..8`, unique lowercase DNS names (`4..128` B, label `1..63` B, no scheme/port/path/wildcard/IP literal) |
| `precond` records | `1..8`, unique from `session_alive`, `console_unlocked`, `media_staged`, `host_allowed` |
| `control` records | `1..64`, unique names, `rect` inside frame, `crop_ref` (`none` or `<64hex>:<tol>[:<delta>]`), `opt_qid` (`none` or `locate_control`) |
| `screen` records | `1..64`, unique names, `1..3` checks of distinct kind (`hash`, `crop`, `model`) naming that screen |
| `step` records | `1..64`, `seq` strictly `1..N`, `wait_ms` `0..30000`, `click` immediately follows `move` to same control |
| `preview` record | `rect` inside frame, closed `qid`, `1..12` unique field names or media slots |
| `gate` record | `step_seq == N`, final step is `click` targeting the same control, closed `qid` |
| `readback` records | `1..4`, known screen, closed `qid`, `wait_ms` `1000..30000` |
| `name` | `3..32` B matching `[a-z][a-z0-9_]{2,31}` |
| `label` | `1..64` B printable ASCII, no leading or trailing space |
| `crop` tolerance | `0..100` |
| `crop` delta | `0..255`, default `0` |
| Total wait budget | `<= 180000` ms (sum of all step and readback waits) |

Closed sets match `docs/posting/playbooks.md` section 1 and section 5:
- Preconditions: `session_alive`, `console_unlocked`, `media_staged`, `host_allowed`.
- Check kinds: `hash`, `crop`, `model`.
- Step kinds: `move`, `click`, `type`, `upload`, `key`, `wait`.
- Post fields: `title`, `short_text`, `body_text`, `event_date`, `event_time`, `lineup`, `dress_code`, `ticket_note`, `event_url`.
- Media slots: `image_1`, `image_2`, `image_3`, `image_4`.
- Key names: `Enter`, `Tab`, `Shift+Tab`, `Escape`, `Backspace`, `ArrowDown`, `ArrowUp`, `Space`.
- Question ids: `session_alive`, `no_blocker`, `screen_matches`, `locate_control`, `preview_matches`, `submit_ready`, `readback_outcome`, `choose_next_step`.

## Struct Layout Notes

- `playbook_screen_t.checks` is indexed by `playbook_check_kind` (`0` = hash, `1` = crop, `2` = model) with a `present` flag.
- `playbook_control_t.crop_delta` uses the former `reserved` byte, so other control offsets and the 144-byte size stay unchanged.
- `playbook_check_t.crop_delta` follows `qid`, growing the struct from 44 to 46 bytes.
- A hash or model check, or a control with `none`, has `crop_delta` `0`.
- `playbook_step_t.arg_index` stores a control index (`move`/`click`), field enum (`type`), media slot enum (`upload`), key enum (`key`), or screen index (`wait`).
- `playbook_preview_t.fields` stores `0..8` for post field enums and `9..12` for `9 + media_slot`.
- `playbook_t` is large (caller holds it in static memory or arena, never by value on the stack).

## Reason Codes

File-level argument and file-size refusals report line `0`, column `0`. All other refusals report 1-based line and column.

- `PLAYBOOK_OK`: Input parsed and validated (or canonical text written) with no error.
- `PLAYBOOK_REFUSED_ARG`: Null output/error pointer, null input pointer with non-zero length, or invalid struct passed to `playbook_write`.
- `PLAYBOOK_REFUSED_SYNTAX`: Bad byte, missing trailing LF, empty line, extra/leading/trailing space, malformed number or name, unknown keyword, or wrong section order.
- `PLAYBOOK_REFUSED_BOUND`: File size, line length, record count, name length, label length, crop tolerance,
  crop delta, step wait, readback wait, or output buffer limit exceeded.
- `PLAYBOOK_REFUSED_VERSION`: Header `format_ver` is not `1`.
- `PLAYBOOK_REFUSED_FRAME`: Header `frame_w` is not `1280` or `frame_h` is not `800`.
- `PLAYBOOK_REFUSED_HOST`: Hostname fails length (`4..128`), DNS label (`1..63`, `[a-z0-9-]`, no edge hyphen), lowercase, or non-numeric final label rules.
- `PLAYBOOK_REFUSED_PRECOND`: Precondition is not in the closed set of four precondition kinds.
- `PLAYBOOK_REFUSED_STEP_KIND`: Step kind is not in the closed set of six step kinds.
- `PLAYBOOK_REFUSED_FIELD`: `type` field or `preview` CSV item is empty or outside approved field names and media slots.
- `PLAYBOOK_REFUSED_MEDIA`: `upload` slot is outside `image_1..image_4`.
- `PLAYBOOK_REFUSED_KEY`: `key` name is outside the closed set of eight single keys.
- `PLAYBOOK_REFUSED_QID`: Question id is outside the closed set of eight ids, or control fallback is neither `none` nor `locate_control`.
- `PLAYBOOK_REFUSED_CHECK_KIND`: Check kind is outside `hash`, `crop`, `model`.
- `PLAYBOOK_REFUSED_RECT`: Rectangle is malformed, has zero width or height, or extends outside `1280 x 800`.
- `PLAYBOOK_REFUSED_HASH`: SHA-256 digest is not exactly 64 lowercase hex digits, or `crop_ref` lacks `:tolerance`.
- `PLAYBOOK_REFUSED_REF`: Referenced control or screen does not exist, or `check` does not name the immediately preceding `screen`.
- `PLAYBOOK_REFUSED_DUPLICATE`: Duplicate host, precondition, control name, screen name, check kind on one screen, or preview CSV item.
- `PLAYBOOK_REFUSED_SEQUENCE`: Step `seq` is not strictly `1..N`, or `click` does not immediately follow `move` to the same control.
- `PLAYBOOK_REFUSED_GATE`: Gate `step_seq` is not the final step `N`, the final step is not `click`, or its control differs from the gate control.
- `PLAYBOOK_REFUSED_WAIT_BUDGET`: Sum of all step and readback `wait_ms` values exceeds `180000`.
