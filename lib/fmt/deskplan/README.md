# lib/fmt/deskplan

Pure parser, validator, and canonical writer for format 2 playbooks that name controls by visible text.
No I/O, no allocation, and no writable static data.
Depends on `//lib/base/core` and on two packages below this one, which other programs may use too:
[`names`](names/README.md) judges and compares visible names, [`address`](address/README.md) judges hosts and paths.

## Interface

- `deskplan_parse(text, out, err)`: parses and validates one format 2 playbook into caller-provided `out`.
  On refusal, zeroes `out`, fills `err` with a closed `deskplan_rc`, 1-based line, and 1-based column, and returns `err->reason`.
  File-level argument and size refusals report line `0`, column `0`.
  All strings are copied into fixed arrays so `text` may be dropped after parsing.
- `deskplan_write(plan, out)`: writes `plan` in canonical byte form into `core_buf_t`.
  Every accepted input writes back byte for byte, and re-parsing gives an equal struct.

## Format and Limits

Records appear strictly in order: `deskplan`, `host` (1..32), `frame_host` (0..8), `start`, `signed_in`, `control` (1..64),
`forbidden` (0..8), `screen` (1..16), `step` (1..64), `compare` (0..64), `money` (0 or 2 lines), `gate` (0 or 1), `readback` (0..4).
Lines end with LF only (`0x0A`); no CR, no empty lines, no leading or trailing space, and single-space separators.
The quoted part is always last. A quoted name has `1..128` bytes and follows the rules of `names`: valid UTF-8, no hidden,
imitated or combining characters, single ASCII spaces inside only, and no word with letters of two alphabets.
Names are compared by how they look: letter case, Cyrillic letters that look like Latin ones, apostrophes and dashes make
no difference.

| Item | Limit |
|---|---|
| File bytes | `1..32768` |
| Line bytes (excluding LF) | `1..4096` |
| Format version | `2` |
| `host` records | `1..32`, unique, `4..128` B, label `1..63` B, 2+ labels, letters-only TLD (2+); `*.` needs 2+ labels and no bare public ending |
| `frame_host` records | `0..8`, unique, quoted, an exact host under the rules of `host`, no `*.` |
| `start` URL | `<= 392` B, `https://` on exact listed host (`http://` only below `.test.example`), path `2..256` B |
| `control` records | `1..64`, unique names, kinds `entry`, `combo`, `button`, `link`, `checkbox`, `radio`, `text` |
| `forbidden` records | `0..8`, no two look the same; each is a clickable control on a screen visited before the gate; `prepare` needs one |
| `screen` records | `1..16`, unique names, path `2..256` B (not `/`), `0..64` unique controls; trailing `/` matches subtree |
| `step` records | `1..64`; waits `0..30000` ms |
| `compare` records | `0..64`, unique `(control, field)` matching typed `(control, field)` |
| `money` records | `prepare` and `submit` only; `money <name> text "<label>"` then `money limit approved` |
| `gate` record | required on `create`, `change`, `delete`, `submit`; forbidden on `check_live`, `check_signed_in`, `prepare` |
| `readback` records | `0..4`, unique `(screen, control)`; required (`>= 1`) unless `check_signed_in` or `prepare` |
| `name` | `3..32` B matching `[a-z][a-z0-9_]{2,31}` |
| Path | `2..256` B, starts with one `/`, only `A-Z a-z 0-9 . _ ~ - /`, no `//`, no segment `.` or `..` |
| Quoted name | `1..128` B, rules of `names` |

## Failure Cases

- `DESKPLAN_REFUSED_ARG`: NULL pointer arg, NULL input with non-zero length, or invalid struct in `deskplan_write`.
- `DESKPLAN_REFUSED_SYNTAX`: empty line, missing LF, CR, tab, extra/edge space, bad number, bad identifier, missing quotes, unknown keyword.
- `DESKPLAN_REFUSED_ORDER`: record out of order or missing required section (`deskplan`, `start`, `signed_in`, `control`, `screen`, `step`, `readback`).
- `DESKPLAN_REFUSED_BOUND`: file, line, name, text, path, URL, wait, or record count limit exceeded, or writer overflow.
- `DESKPLAN_REFUSED_VERSION`: header version is not `2`.
- `DESKPLAN_REFUSED_JOB`: header job is not one of the 7 closed jobs.
- `DESKPLAN_REFUSED_HOST`: invalid host syntax, fewer than 2 labels, non-alpha or 1-letter TLD, uppercase, trailing dot, port, userinfo, or `*`.
- `DESKPLAN_REFUSED_WILDCARD`: host starts with `*.` followed by fewer than two labels or only a bare public ending (e.g. `*.co.uk`).
- `DESKPLAN_REFUSED_URL`: malformed `start` URL (missing `/`, empty host, userinfo, port, bad path bytes, `//`, `.`/`..`, or `/`).
- `DESKPLAN_REFUSED_SCHEME`: scheme is not `https://`, or `http://` host is not strictly below `.test.example`.
- `DESKPLAN_REFUSED_URL_HOST`: `start` host matches no exact listed `host` (wildcards never satisfy `start`).
- `DESKPLAN_REFUSED_PATH`: `screen` path is `/`, lacks leading `/`, has disallowed bytes, `//`, or segment `.`/`..`.
- `DESKPLAN_REFUSED_CONTROL_KIND`: bad role for `control`, `signed_in`, `money`, `step`, `compare`, or `gate` (`radio` allows `click` and `check`).
- `DESKPLAN_REFUSED_TEXT`: a quoted name that `names` refuses.
- `DESKPLAN_REFUSED_STEP_KIND`: step kind outside the 9 closed kinds (including `move`).
- `DESKPLAN_REFUSED_JOB_STEP`: step other than `open`/`scroll`, or `compare`, inside `check_live` or `check_signed_in`.
- `DESKPLAN_REFUSED_FIELD`: field outside format 1's 9 post fields.
- `DESKPLAN_REFUSED_MEDIA`: upload slot outside `image_1..image_4`.
- `DESKPLAN_REFUSED_KEY`: key outside the 6 allowed keys (`Tab`, `Shift+Tab`, `Escape`, `Backspace`, `ArrowDown`, `ArrowUp`); `Enter` and `Space` are refused.
- `DESKPLAN_REFUSED_REF`: unknown control or screen name.
- `DESKPLAN_REFUSED_DUPLICATE`: duplicate host or frame host, control, two clickable or two forbidden names that look the same,
  screen, screen control, compare, readback, money, or money name.
- `DESKPLAN_REFUSED_UNUSED`: declared control or screen is never referenced.
- `DESKPLAN_REFUSED_COMPARE`: typed `(control, field)` lacks a matching `compare`, or orphan `compare` lacks a matching `type`.
- `DESKPLAN_REFUSED_MONEY`: `money` malformed, missing `limit approved`, missing on `prepare`/`submit`, or present on another job.
- `DESKPLAN_REFUSED_GATE`: missing, forbidden, or duplicate `gate`; the gate's control is not on the gate's screen; the last `open`, or `start` when
  there is no `open`, does not lead to the gate's screen; a step's control or a `select` option looks like the gate.
- `DESKPLAN_REFUSED_FORBIDDEN`: `prepare` has no `forbidden` line; a step's control or a `select` option looks like a forbidden name;
  a forbidden name looks like the gate, or is no clickable control on a screen visited before the gate.

`deskplan_t` is about 32 KB; callers hold it in static memory or an arena, never on the stack.
