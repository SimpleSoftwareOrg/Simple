# `apps/factory/panels/log`

The newest lines of a run's log in a `LogView`, for all widths. Pure: no clock, no state, no allocation.

## What it shows

Children in order: `head`, `about` (title and `parts_look_of` state), `older` (only when `older > 0`, e.g. "1,204 older lines are not shown"), `view` (`LogView`, label "Log", `maxLines: 40`, `followTail: true`, `diff: false`, catalog `io.github.simplesoftwareorg.jui.log.v1`).

- When `lines == 0`: only `head`, no view.
- No buttons at all; a line that looks like a button stays a line.
- Unsound facts (`!panel_sound`, `text_bytes > PANEL_LOG_MOST`, line count disagreeing with `lines`, or `older + lines != head.total`) draw nothing and return 0.
- `LOG_PARTS` is 9. Set `panels_row.parts_max` to `LOG_PARTS + 1` when `scrolls` is false.

## Lines and key

`log_lines` fills a `viewlog_text` with `plain: false`, `first: older`, and `end: older + lines`. `viewlog_append` hides keys again. It returns false when facts are unsound, `lines == 0`, or `run` masked by `0x7fffffffffffffff` is 0.

The `key` is `run & 0x7fffffffffffffff` (bit 63 cleared), so it can never equal a `code_lines` key (bit 63 set).

Send lines with `viewlog_append` after the surface parts, with one `viewlog_cursor` for each client. Call `viewlog_forget` after a fresh surface. Today `viewlog_append` writes `"surfaceId":"run","componentId":"run_log"`. Only one `LogView` may be on a page of the web (jui#883).

Because `viewlog` is a helper of `factory_work/run`, this package reaches `viewlog.h` through `//systems/factory_work/run/run_screen:look`.

## Presses

- None.

## Not here

- File list, remarks, folding by step, search and wide layout.
