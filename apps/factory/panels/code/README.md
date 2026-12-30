# `apps/factory/panels/code`

One part of a run's change as coloured lines in a `LogView`, for all widths. Pure: no clock, no state, no allocation.

## What it shows

Children in order: `head`, `title`, `size`, `marks`, `which`, `waits` (only while `opened < parts`), `buttons` (only while `parts > 1`), `view` (`LogView`, label "Change", `diff: true`, `maxLines: 0`, `followTail: false`, catalog `io.github.simplesoftwareorg.jui.log.v1`).

- Size: "3 files, +38 −2, 5.2 KB", or "not known" without `PANEL_HAS_CHANGE`.
- Marks: "Nobody looked for keys yet" without `PANEL_HAS_MARKS`, "No line looks like a key or a path" when 0, or "N lines look like a key or a path: nothing on this page is hidden".
- Parts: "The whole change" when `parts == 1`, else "Part P of T, O opened".
- When `part == 0` or `parts == 0`: only `head`, no view.
- Unsound facts (`!panel_sound`, `text_bytes > PANEL_CODE_MOST`, `part > parts`, `opened > parts`, `head.total != parts`) draw nothing and return 0.
- `CODE_PARTS` is 17. Set `panels_row.parts_max` to `CODE_PARTS + 1` when `scrolls` is false.

## Lines and key

`code_lines` fills a `viewlog_text` with `plain: true`, `first: 0` and `end` equal to the line count. It returns false when facts are unsound or there is nothing to show (`part == 0`, `parts == 0`, or `text_bytes == 0`).

The `key` is FNV-1a 64-bit over `run` (8 bytes, little-endian), the first 8 bytes of `change.digest`, and `part` (4 bytes, little-endian), with bit 63 set (`0x8000000000000000`). Bit 63 keeps it disjoint from `log_lines` (which clears bit 63).

Send lines with `viewlog_append` after the surface parts, with one `viewlog_cursor` for each client. Call `viewlog_forget` after a fresh surface. Today `viewlog_append` writes `"surfaceId":"run","componentId":"run_log"`. Only one `LogView` may be on a page of the web (jui#883).

Because `viewlog` is a helper of `factory_work/run`, this package reaches `viewlog.h` through `//systems/factory_work/run/run_screen:look`.

## Presses

- `code.previous` (when `part > 1`) and `code.next` (when `part < parts`), each carrying `run`, `patch` (first 8 lowercase hex digits of `digest`) and `part` (the target part).

## Not here

- File list, remarks, folding by step, search and wide layout.
