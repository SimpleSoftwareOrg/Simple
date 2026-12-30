# `blockpage/body`: validate and write a finished body

A pure helper package for `lib/view/blockpage`. It checks a finished body's JSON `parts` array and `data` object and writes them into caller storage:

- Every part id, link (`child`, `trigger`, `content`), and entry in `children` must start with `c_` and name exactly one part in `parts`.
- `c_body` must appear exactly once, `c_foot` once when `foot` is true and not at all when false, and at most one part may have `"variant":"primary"`.
- `parts` may have at most `SCREENFRAME_ROOM_COMPONENTS` (480) entries; `data` may have at most `out->members_max` entries with sound names other than
  `nav` and `screendoc_answers`.
- Each data member is recorded in `out->members` pointing into `out->data_bytes` after `core_buf_len(out->kept_data)`.
- Bounds on hostile input: `blockpage_body_named` scans `parts`, which is bounded by `SCREENFRAME_ROOM_COMPONENTS` (480); `json_parse` uses default
  `jdom` limits.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_body_check_test` | valid body and `foot`, missing/duplicate `c_body`, `c_foot` mismatch, non-`c_` id/link, two `primary` buttons, reserved data keys, 480/481 parts, 8/9 data members |
| `blockpage_body_fuzz` | arbitrary bytes as `parts` and `data` through `blockpage_body_check` |
