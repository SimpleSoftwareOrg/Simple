# lib/fmt/cff: OpenType CFF outline reader

`lib/fmt/cff` reads a standalone OpenType `CFF ` table (Adobe Technical Notes 5176 and 5177) and decodes a
glyph's Type 2 charstring into moves, lines and cubic Bezier curves. It uses static caller-owned memory only:
no allocation, no recursion, no floating point, no variable-length arrays and no writable static data.

## API

| Symbol | Meaning |
|---|---|
| `cff_open(face, table, length)` | Parses header, Name, Top DICT, String, Global Subr INDEX, `CharStrings`, `Private`, and local `Subrs`. Clears `face` on error. Keeps `table`, which must stay alive and unchanged. |
| `cff_outline(face, glyph, outline)` | Decodes `glyph` into `outline->steps[0..outline->count - 1]`. Sets `outline->count` to 0 on refusal or empty glyph. |
| `cff_subr_bias(count)` | Returns Type 2 subroutine bias: 107 below 1,240, 1,131 below 33,900, and 32,768 at 33,900 and above. |

## Units and rounding

- Internally, Type 2 charstring numbers and the current point are signed 16.16 fixed-point (`int32_t`).
- Output points (`cff_point_t.coord_x`, `cff_point_t.coord_y`) are `int32_t` in **1/256 of a font unit**.
- Each emitted point is rounded once from 16.16 to 1/256, half away from zero.
- Move and line steps store the point in `points[0]` and zero `points[1]` and `points[2]`.
- Curve steps store control point 1 in `points[0]`, control point 2 in `points[1]`, and end point in `points[2]`.
- A contour is closed by the next move step or the end of the outline.
- The optional advance width before the first stack-clearing operator is skipped and not reported.
- Any coordinate addition that leaves signed 16.16 `int32_t` range returns `CFF_COORD_OVERFLOW` without wrapping.

## What is read

- CFF table version `1.0` (`major == 1`, `minor == 0`), header size `>= 4`, header offset size `1..4`.
- Name INDEX and Top DICT INDEX with exactly 1 entry each.
- String INDEX and Global Subr INDEX (may be empty, `count == 0`, 2 bytes).
- Top DICT integers and BCD reals (byte `30`); `CharstringType` (default 2, must be 2), `FontMatrix` (default `[0.001 0 0 0.001 0 0]`), `CharStrings`, `Private`.
- `Private` DICT (required; `0 0` is allowed as an empty Private DICT) and optional relative `Subrs` INDEX.
- Every INDEX validates offset size (`1..4`), first offset `== 1`, non-decreasing offsets, and bounds without overflowing additions.
- Type 2 charstring operands: 1-byte (`32..246`), 2-byte (`247..254`), 3-byte signed 16-bit (`28`), and 5-byte signed 16.16 fixed-point (`255`).
- Hint ops (`hstem`, `vstem`, `hstemhm`, `vstemhm`, `hintmask`, `cntrmask`): counted and masks skipped, including implicit `vstemhm` values.
- Path ops: `rmoveto`, `hmoveto`, `vmoveto`, `rlineto`, `hlineto`, `vlineto`, `rrcurveto`, `rcurveline`, `rlinecurve`, `vvcurveto`, `hhcurveto`, `vhcurveto`, `hvcurveto`.
- Flex operators: `hflex`, `flex`, `hflex1`, `flex1`.
- Subroutine operators: `callsubr`, `callgsubr`, `return`, and `endchar`.

## What is refused

- `table == NULL` or `face == NULL` or `outline == NULL`: `CFF_ARG`.
- `length > 4,194,304`: `CFF_TABLE_TOO_LARGE`.
- Version other than `1.0`: `CFF_BAD_VERSION`.
- Header size `< 4`: `CFF_BAD_HEADER`.
- Header or INDEX offset size outside `1..4`: `CFF_BAD_OFF_SIZE`.
- Name or Top DICT INDEX count other than 1: `CFF_BAD_FONT_COUNT`.
- First INDEX offset not 1, decreasing offsets, or offset past end of table: `CFF_BAD_INDEX`.
- Reserved/truncated DICT numbers, bad BCD real, leftover or > 48 DICT operands, duplicate `CharStrings`/`CharstringType`/`FontMatrix`/`Subrs`, or `Private` in `Private`: `CFF_BAD_DICT`.
- `ROS`, `FDArray`, or `FDSelect` (CID fonts): `CFF_CID_FONT`.
- `CharstringType` other than integer 2: `CFF_BAD_CHARSTRING_TYPE`.
- `FontMatrix` other than `[0.001, 0, 0, 0.001, 0, 0]`: `CFF_BAD_FONT_MATRIX`.
- Missing `CharStrings` or `CharStrings` count 0: `CFF_MISSING_CHARSTRINGS`.
- Missing `Private`: `CFF_MISSING_PRIVATE`. Second `Private`: `CFF_DUPLICATE_PRIVATE`.
- Negative, out-of-range, or overlapping `CharStrings`, `Private`, or `Subrs` offsets: `CFF_BAD_OFFSET`.
- `CharStrings` count `> 65,535` is refused by `CFF_TOO_MANY_GLYPHS` (note: CFF 1.0 `Card16` encodes at most 65,535, so 65,536 cannot appear in a CFF table).
- `endchar` with 4 or 5 operands (deprecated accented form): `CFF_SEAC_REFUSED`.
- Arithmetic, logical, stack manipulation, storage, random, `dotsection`, reserved, and unknown charstring operators: `CFF_BAD_OPERATOR`.
- Line, curve or flex before moveto; stem after moveto or mask; implicit mask stems after moveto or mask; bad operand counts; second width: `CFF_BAD_CHARSTRING`.
- Non-integer or out-of-range subroutine index: `CFF_BAD_SUBR`.
- More than 10 nested subroutine calls: `CFF_SUBR_DEPTH`.
- Direct or indirect subroutine recursion: `CFF_SUBR_RECURSION`.
- `return` at top level: `CFF_BAD_RETURN`.
- Charstring or subroutine ending without `endchar` or `return`: `CFF_MISSING_ENDCHAR`.

## Limits

| Limit | Constant | Value |
|---|---|---|
| Table size | `CFF_TABLE_MAX` | 4,194,304 bytes |
| Glyphs | `CFF_GLYPHS_MAX` | 65,535 |
| Steps per glyph | `CFF_STEPS_MAX` | 1,024 |
| Operand stack | `CFF_STACK_MAX` | 48 |
| Subroutine nesting depth | `CFF_SUBR_DEPTH_MAX` | 10 |
| Operators per glyph | `CFF_OPS_MAX` | 65,536 |
| Hints per glyph | `CFF_HINTS_MAX` | 96 |

## Result codes

| Code | Value | Meaning |
|---|---|---|
| `CFF_OK` | 0 | Success with at least 1 outline step. |
| `CFF_EMPTY_GLYPH` | 1 | Valid glyph with 0 steps (such as space). |
| `CFF_ARG` | 2 | Null argument. |
| `CFF_NOT_OPEN` | 3 | `cff_outline` called on an unopened or failed `cff_face_t`. |
| `CFF_TABLE_TOO_LARGE` | 4 | Table exceeds 4,194,304 bytes. |
| `CFF_TRUNCATED` | 5 | Input ended before a required field or mask byte. |
| `CFF_BAD_VERSION` | 6 | Version is not `1.0`. |
| `CFF_BAD_HEADER` | 7 | Header size is below 4. |
| `CFF_BAD_OFF_SIZE` | 8 | Offset size is outside `1..4`. |
| `CFF_BAD_INDEX` | 9 | Bad INDEX offsets or slot. |
| `CFF_BAD_FONT_COUNT` | 10 | Name or Top DICT INDEX count is not 1. |
| `CFF_BAD_DICT` | 11 | Malformed, truncated, or invalid DICT entry. |
| `CFF_CID_FONT` | 12 | CID font operator found. |
| `CFF_BAD_CHARSTRING_TYPE` | 13 | CharstringType is not 2. |
| `CFF_BAD_FONT_MATRIX` | 14 | FontMatrix is not `[0.001 0 0 0.001 0 0]`. |
| `CFF_MISSING_CHARSTRINGS` | 15 | Missing or empty `CharStrings`. |
| `CFF_MISSING_PRIVATE` | 16 | Missing `Private` DICT. |
| `CFF_DUPLICATE_PRIVATE` | 17 | Second `Private` DICT. |
| `CFF_BAD_OFFSET` | 18 | Offset out of range, negative, or overlapping header/index data. |
| `CFF_TOO_MANY_GLYPHS` | 19 | Glyph count above 65,535. |
| `CFF_BAD_GLYPH` | 20 | Glyph index not below glyph count. |
| `CFF_STACK_OVERFLOW` | 21 | Operand stack exceeded 48 entries. |
| `CFF_STACK_UNDERFLOW` | 22 | Subroutine call with empty operand stack. |
| `CFF_BAD_OPERATOR` | 23 | Refused, reserved, or unknown operator. |
| `CFF_BAD_CHARSTRING` | 24 | Invalid operator order, width, or operand count. |
| `CFF_SEAC_REFUSED` | 25 | Deprecated 4- or 5-operand `endchar`. |
| `CFF_BAD_SUBR` | 26 | Invalid or out-of-range subroutine number. |
| `CFF_SUBR_DEPTH` | 27 | Subroutine call depth exceeded 10. |
| `CFF_SUBR_RECURSION` | 28 | Direct or indirect subroutine recursion. |
| `CFF_BAD_RETURN` | 29 | `return` at top level. |
| `CFF_TOO_MANY_OPS` | 30 | Operator count exceeded 65,536. |
| `CFF_TOO_MANY_STEPS` | 31 | Outline exceeded 1,024 steps. |
| `CFF_TOO_MANY_HINTS` | 32 | Hint count exceeded 96. |
| `CFF_COORD_OVERFLOW` | 33 | Coordinate sum overflowed signed 16.16 range. |
| `CFF_MISSING_ENDCHAR` | 34 | Stream ended without `endchar` or `return`. |

## Tests and fuzzing

- `cff_shapes_test`: box, lines, space, curve ops, flex forms, nested global/local subrs, hint masks of 1 and 9 hints, implicit `vstemhm`, width, rounding.
- `cff_open_test`: pinned codes, args, header, font counts, INDEX checks, DICT and BCD reals, `CharstringType`, `ROS`, `FontMatrix`, `Private`, `Subrs`, max offsets.
- `cff_limits_test`: `cff_subr_bias`, 4 MiB table, 65,535 glyphs, 1,024 steps, 48 stack, depth 10, recursion, return, 65,536 ops, 96 hints, overflow, `seac`, bad ops.
- `cff_truncate_test`: cuts a rich table (extra header bytes, BCD matrix, strings, subrs, 9-hint mask, curves, flex) at every byte and in trailing padding.
- `cff_open_fuzz`: arbitrary bytes fed to `cff_open` and `cff_outline`.
- `cff_charstring_fuzz`: arbitrary bytes wrapped as glyph 0 and as split global subr, local subr and glyph 0.
