# lib/draw/ink: deterministic signed-area coverage rasterizer

`ink` converts moves, lines, quadratic curves and cubic curves in 1/256-pixel integer coordinates into one coverage byte
per pixel of a caller-chosen box. It uses whole numbers only, allocates no memory, uses no recursion and keeps no
writable static data. The same input produces the same bytes on every machine and compiler.

## Interface

- `ink_begin(work, box, cells, cells_cap)`: resets `work`, validates `box` and `cells_cap`, zeros the first
  `width * height` cells and records the box origin and size.
- `ink_move(work, point)`: validates `point`, closes the previous open contour if its end differs from its start, and
  starts a new contour at `point`.
- `ink_line(work, point)`: appends one line segment from the current point to `point`.
- `ink_quad(work, control, end)`: splits a quadratic Bezier curve into 1 to 64 line segments and appends them.
- `ink_cubic(work, first, second, end)`: splits a cubic Bezier curve into 1 to 64 line segments and appends them.
- `ink_end(work, sink)`: validates `sink`, closes the final open contour, computes the running sum per row and calls
  `sink->emit` once per row from `0` to `height - 1`.

Every path call checks the open state first. Once any call refuses `work`, later path calls and `ink_end` return the
same code and `ink_end` emits no rows. After `ink_end` succeeds, further calls return `INK_REFUSED_FINISHED` until
`ink_begin` resets `work`.

## Coordinates and clipping

Coordinates are `int32_t` in 1/256 of a pixel (`INK_SUBPIX = 256`). The `y` axis grows downwards. Every point lies in
`[-4194304, 4194304]`. The box corner (`left`, `top`) is in whole pixels; the box edges `[left, left + width]` and
`[top, top + height]` must lie in `[-16384, 16384]`, matching the coordinate range in 1/256-pixel units.

Every segment is shifted into box-local coordinates and canonicalized so `start_y < end_y` (recording `dir = +1` or
`dir = -1`). Horizontal segments are ignored for coverage. Parts above `0` or below `height * 256` are dropped. A sloped line is interpolated between its uncut row ends, so a cut never changes a kept byte.
Parts
right of `width * 256` are dropped. Parts left of or on `0` add `dir * delta_y` directly to `cells[row * width].cover`
so they still feed the row's running sum.

## Curve flattening

Curves are evaluated directly with exact rational Bernstein polynomials in `int64_t`, rounded half up
(`ink_div_half_up`), so a curve moved by whole pixels rounds the same way on both sides of zero. Reversing a curve's control points evaluates the same intermediate points in reverse
order.

For `steps` in `1..64` (choosing the smallest `steps` meeting the bound, or `64` if none fits):

- Quadratic `(start, ctrl, end)`:
  `diff = start - 2 * ctrl + end`. The maximum curve-to-chord distance of each piece is at most
  `|diff| / (4 * steps^2)`. Requiring `<= 12` subpixels (`3/64` pixel, leaving margin below `1/16` pixel after
  rounding) gives `diff_x^2 + diff_y^2 <= (48 * steps^2)^2`.
- Cubic `(start, first, second, end)`:
  `first_diff = start - 2 * first + second` and `second_diff = first - 2 * second + end`. Each piece deviates from its
  chord by at most `(3 / 4) * max(|first_diff|, |second_diff|) / steps^2`. Requiring `<= 12` subpixels gives
  `max(|first_diff|^2, |second_diff|^2) <= (16 * steps^2)^2`.

Both factors satisfy `12` subpixels (`3/64` pixel) before rounding and stay below `1/16` pixel (`16` subpixels) after
rounding when `steps < 64`. Intermediate Bernstein numerators are at most `64^3 * 2^22 = 2^40`, well below `int64_t`.
Squared distance metrics are at most `2 * (4 * 2^22)^2 = 2^49`, well below `uint64_t`.

## Signed-area cells and overflow proof

Each pixel cell holds two `int32_t` values (`cover` and `rem`) representing the exact signed delta
`cover * 512 + rem` in units of `1 / 131072` of a pixel (`2 * 256 * 256 = 131072`), keeping `0 <= rem <= 511`.

For a single clipped row segment with `signed_dy` in `[-256, 256]` and local column `x` endpoints `fx0, fx1` in
`[0, 256]`, let `fx_sum = fx0 + fx1` in `[0, 512]`:

- cell `(row, col)` adds `signed_dy * (512 - fx_sum)`
- cell `(row, col + 1)` (if inside the box) adds `signed_dy * fx_sum`

Each term is in `[-131072, 131072]`. Because `rem` is in `[0, 511]`, `rem + delta` stays in `[-131072, 131583]`, and
Euclidean carry modulo `512` keeps `0 <= rem <= 511` while adding a carry in `[-256, 256]` to `cover`.

A single straight line clipped to one row has monotonic `y`, so the sum of magnitudes it adds to any single cell (via
left-clip, `col`, or `col - 1`) is at most `256 * 512 = 131072`. With at most `65536` lines per shape:

- Exact accumulated value per cell or row prefix: `|total| <= 65536 * 131072 = 8589934592` (`2^33`).
- `cover` per cell or row prefix: `|cover| <= 65536 * 256 = 16777216` (`2^24`), 128x below `INT32_MAX = 2147483647`.
- `rem` per cell or row prefix: `0 <= rem <= 511`; `acc_rem + cell.rem <= 1022`.
- Intermediate `acc_cover + cell.cover + 1` in `ink_accum_cell` is in `[-33554432, 33554433]`, 64x below `INT32_MAX`.
- Coverage conversion uses `mag = |total|`, capped at `131072`, mapped by `(mag * 255 + 65536) / 131072`, giving `0..255`.

Non-zero winding is implemented by taking `|total|` before capping at `255`. Opposite contours cancel to create holes;
overlapping contours in the same direction stay capped at `255`.

## Limits

| Item | Limit |
|---|---|
| `INK_SUBPIX` | `256` per pixel |
| `INK_COORD_MIN` / `INK_COORD_MAX` | `-4194304` / `4194304` |
| `INK_BOX_COORD_MIN` / `INK_BOX_COORD_MAX` | `-16384` / `16384` (whole pixels) |
| `INK_WIDTH_MAX` | `2778` |
| `INK_HEIGHT_MAX` | `1920` |
| `INK_CELLS_MAX` | `1048576` |
| `INK_LINES_MAX` | `65536` (every `ink_line`, closing edge, and flattened curve piece counts) |
| `INK_CURVE_STEPS_MAX` | `64` |
| `INK_COVER_ABS_MAX` | `16777216` |
| `INK_REM_BASE` | `512` |

## Result codes

| Code | Number | Meaning |
|---|---|---|
| `INK_OK` | 0 | Accepted or finished |
| `INK_REFUSED_NULL` | 1 | NULL `work`, `box`, `cells`, `sink`, `sink->emit`, or `sink->row_buf` |
| `INK_REFUSED_BOX` | 2 | Zero/oversized box, cell count over `1048576`, or box outside `[-16384, 16384]` |
| `INK_REFUSED_CAPACITY` | 3 | `cells_cap < width * height` or `sink->row_cap < width` |
| `INK_REFUSED_COORD` | 4 | Point coordinate outside `[-4194304, 4194304]` |
| `INK_REFUSED_NO_CONTOUR` | 5 | `ink_line`, `ink_quad`, or `ink_cubic` called before `ink_move` |
| `INK_REFUSED_TOO_MANY_LINES` | 6 | Adding the line, closing segment, or curve pieces would exceed `65536` |
| `INK_REFUSED_SINK` | 7 | `sink->emit` returned `false` |
| `INK_REFUSED_FINISHED` | 8 | Path call or `ink_end` called after `ink_end` already succeeded |

Check order in `ink_begin`: NULL `work`, zero `work`, NULL `box`/`cells`, box dimensions, box origin, `cells_cap`.
Check order in `ink_end`: open state, NULL `sink`/`emit`/`row_buf`, `row_cap`, close final contour, emit rows.

## Layout

- `ink.h`: public constants, codes, structs and entry points.
- `src/ink_internal.h`: private types and helpers shared across `src/`.
- `src/ink_raster.c`: integer math, cell carry, edge clipping, row stepping and coverage emission.
- `src/ink.c`: validation, curve flattening and public path entry points.
- `tests/ink_shapes_test.c`: exact pixel-edge boxes, subpixel shifts, triangle, hole, double box, clipping and symmetry.
- `tests/ink_curve_test.c`: radius-100 cubic circle area within 0.1%, pinned SHA-256, curve accuracy and reversal.
- `tests/ink_limits_test.c`: pinned constants/codes/sizes, limit boundaries, refusals, dirty reuse and 65536-line stress.
- `tests/ink_moved_test.c`: curves moved across zero and boxes that cut a shape give the same bytes.
- `tests/ink_fuzz.c`: fuzz target over arbitrary boxes and path commands with buffer canaries and range checks.
