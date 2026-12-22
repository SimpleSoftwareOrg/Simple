# lib/fmt/jpeghead: JPEG structure and size checker

`jpeghead_read` validates the full marker and scan structure of a JPEG byte span in memory and reports its
width, height and whether it is progressive (`SOF2`). It decodes no pixel. On any refusal, `info` is set
to all zero (`width = 0`, `height = 0`, `progressive = false`) whenever `info` is not NULL.

The module keeps no mutable state, allocates nothing, makes no recursive call and runs in time linear in
the input length. It depends on no other module.

## API

| Declaration | Meaning |
|---|---|
| `JPEGHEAD_BYTES_MIN` | 1 |
| `JPEGHEAD_BYTES_MAX` | 1,048,576 |
| `JPEGHEAD_WIDTH_MAX` | 4,096 |
| `JPEGHEAD_HEIGHT_MAX` | 4,096 |
| `JPEGHEAD_FILL_MAX` | 16 |
| `JPEGHEAD_SCANS_MAX` | 64 |
| `JPEGHEAD_SEGMENT_LEN_MIN` | 2 |
| `JPEGHEAD_SEGMENT_LEN_MAX` | 65,535 |
| `JPEGHEAD_COMPONENTS` | 3 |
| `JPEGHEAD_PRECISION_BITS` | 8 |
| `JPEGHEAD_APP0_PAYLOAD` | 14 |
| `JPEGHEAD_DRI_PAYLOAD` | 2 |
| `JPEGHEAD_SOF_PAYLOAD` | 15 |
| `JPEGHEAD_DQT_TABLES_MAX` | 4 |
| `JPEGHEAD_DQT_BYTES_8` | 64 |
| `JPEGHEAD_DQT_BYTES_16` | 128 |
| `JPEGHEAD_DHT_TABLES_MAX` | 4 |
| `JPEGHEAD_DHT_COUNTS` | 16 |
| `JPEGHEAD_DHT_SYMBOLS_MAX` | 256 |
| `jpeghead_info_t` | `width` (`uint32_t`), `height` (`uint32_t`), `progressive` (`bool`) |
| `jpeghead_read(bytes, length, info)` | Checks the full JPEG and returns a `jpeghead_rc_t` |

## Accepted form

- File length is 1 to 1,048,576 bytes; 0 and 1,048,577 are refused with `JPEGHEAD_BAD_LENGTH`.
- First two bytes are `FF D8` (`SOI`), with no leading fill bytes.
- Last two bytes are `FF D9` (`EOI`). Bytes after `EOI` are refused with `JPEGHEAD_TRAILING_DATA`.
- Before any marker after `SOI`, at most 16 `FF` fill bytes are allowed (at most 17 consecutive `FF`
  bytes followed by the marker byte).
- Segment markers (`APP0`, `DQT`, `DHT`, `DRI`, `SOF0`, `SOF2`, `SOS`) carry a big-endian 16-bit length
  field in `2..65,535` that must lie inside the input.
- Allowed markers:
  - `APP0` (`FF E0`): exactly one `APP0`, and it must be the first segment after `FF D8`. A missing one
    is refused with `JPEGHEAD_MISSING_APP0`, a second one with `JPEGHEAD_DUPLICATE_APP0` and one after
    another segment with `JPEGHEAD_APP0_ORDER`. Its payload must be exact length 14 (segment length 16),
    begin with `JFIF\0`, and have both thumbnail dimensions equal to 0.
  - `DQT` (`FF DB`): one or more whole tables whose sizes add up exactly to the segment length. Each
    table begins with one info byte (high half `0` or `1`, low half `0..3`), followed by 64 bytes when
    the high half is `0` or 128 bytes when the high half is `1`. Each table id (`0..3`) may be defined at
    most once in the whole file. Anything else is refused with `JPEGHEAD_BAD_DQT`.
  - `DHT` (`FF C4`): one or more whole tables whose sizes add up exactly to the segment length. Each
    table begins with one info byte (high half `0` or `1`, low half `0..3`), 16 count bytes whose sum is
    at most 256, and then that many symbol bytes. A table may be defined again later. Anything else is
    refused with `JPEGHEAD_BAD_DHT`.
  - At least one `DQT` and one `DHT` must appear before the first `SOS`.
  - `DRI` (`FF DD`): segment length must be exact 4 (payload length 2). A non-zero interval enables
    restart markers in following scans; a zero interval disables them.
  - `SOF0` (`FF C0`) and `SOF2` (`FF C2`): exactly one frame header before the first `SOS`, payload
    length 15 (segment length 17), precision 8, height and width each in `1..4,096`, exactly 3
    components with ids 1, 2, 3 in order, and horizontal and vertical sampling factors each 1 or 2.
  - `SOS` (`FF DA`): requires the frame header, at least one `DQT` and at least one `DHT`. Segment
    payload length must be `4 + 2 * component_count`. For `SOF0`, exactly one scan with all 3
    distinct components in `{1, 2, 3}`. For `SOF2`, 1 to 64 scans, each with 1 to 3 distinct
    components in `{1, 2, 3}`.
  - Inside a scan: `FF 00` is byte-stuffed data; `FF D0..D7` (`RST0..RST7`) is allowed only when the
    most recent `DRI` value is non-zero; any other `FF xx` (including `FF FF`) ends the scan and is
    parsed by the outer marker loop. Empty scan data (a scan header followed immediately by a marker
    other than an allowed `RST0..RST7`) is refused with `JPEGHEAD_EMPTY_SCAN`.
  - `EOI` (`FF D9`): ends the file at the exact end of input after `APP0`, a valid frame, tables and
    at least one scan.
- `APP1..APP15` (`FF E1..EF`) and `COM` (`FF FE`) are refused with `JPEGHEAD_PRIVATE_DATA`.
- Every other marker (including `RST0..RST7` outside a scan and a second `SOI`) is refused.

## Limits and strict choices

- Input size: 1 to 1,048,576 bytes.
- Width and height: 1 to 4,096 pixels.
- Fill bytes before a marker: at most 16.
- Scans: 1 for `SOF0`, 1 to 64 for `SOF2`.
- Segment length field: 2 to 65,535 bytes.
- `APP0` payload must be exactly 14 bytes so no extra data can hide after the 0 by 0 thumbnail bytes.
- `DQT` table ids `0..3` may each be defined at most once across the file.
- Frame component ids must appear in order `1, 2, 3`.
- Inside a scan, `FF FF` ends the scan and enters marker parsing; therefore `FF FF D0` is treated as
  a restart marker outside a scan and refused with `JPEGHEAD_BAD_RESTART`.
- `DQT` table values, `DHT` symbol tables and entropy-coded pixel data are not decoded. A file accepted
  by `jpeghead_read` has a clean marker structure and bounded dimensions, but its compressed pixel data
  and table contents may still be damaged or unrenderable.

## Result codes

| Constant | Number | Meaning |
|---|---|---|
| `JPEGHEAD_OK` | 0 | Valid JPEG structure; `info` is filled. |
| `JPEGHEAD_ARG` | 1 | `bytes` or `info` is NULL. |
| `JPEGHEAD_BAD_LENGTH` | 2 | Length is 0 or above 1,048,576. |
| `JPEGHEAD_TRUNCATED` | 3 | Input ends inside `SOI`, a marker, a segment or after `FF` in a scan. |
| `JPEGHEAD_BAD_SOI` | 4 | First two bytes are not `FF D8`. |
| `JPEGHEAD_MISSING_EOI` | 5 | Input ends without `FF D9`. |
| `JPEGHEAD_TRAILING_DATA` | 6 | Extra bytes follow `FF D9`. |
| `JPEGHEAD_TOO_MANY_FILL` | 7 | More than 16 `FF` fill bytes precede a marker. |
| `JPEGHEAD_BAD_SEGMENT_LENGTH` | 8 | A segment length field is below 2. |
| `JPEGHEAD_PRIVATE_DATA` | 9 | Marker is `APP1..APP15` or `COM`. |
| `JPEGHEAD_BAD_MARKER` | 10 | Unexpected or disallowed marker byte. |
| `JPEGHEAD_BAD_APP0` | 11 | `APP0` is not an exact 14-byte `JFIF\0` payload with a 0 by 0 thumbnail. |
| `JPEGHEAD_BAD_DRI` | 12 | `DRI` segment length is not 4 (payload length is not 2). |
| `JPEGHEAD_DUPLICATE_FRAME` | 13 | More than one `SOF0` or `SOF2` segment. |
| `JPEGHEAD_MISSING_FRAME` | 14 | `SOS` or `EOI` reached before a frame header. |
| `JPEGHEAD_BAD_FRAME` | 15 | Frame header payload length is invalid. |
| `JPEGHEAD_BAD_WIDTH` | 16 | Width is 0 or above 4,096. |
| `JPEGHEAD_BAD_HEIGHT` | 17 | Height is 0 or above 4,096. |
| `JPEGHEAD_BAD_PRECISION` | 18 | Sample precision is not 8. |
| `JPEGHEAD_BAD_COMPONENTS` | 19 | Frame component count is not 3 or ids are not 1, 2, 3. |
| `JPEGHEAD_BAD_SAMPLING` | 20 | A sampling factor is neither 1 nor 2. |
| `JPEGHEAD_MISSING_TABLES` | 21 | `SOS` or `EOI` reached without both `DQT` and `DHT`. |
| `JPEGHEAD_BAD_SCAN` | 22 | `SOS` header length, component count or component ids are invalid. |
| `JPEGHEAD_TOO_MANY_SCANS` | 23 | More than 1 scan for `SOF0` or more than 64 scans for `SOF2`. |
| `JPEGHEAD_MISSING_SCAN` | 24 | `EOI` reached before any `SOS` segment. |
| `JPEGHEAD_BAD_RESTART` | 25 | `RST0..RST7` outside a scan or without a non-zero `DRI`. |
| `JPEGHEAD_MISSING_APP0` | 26 | File ends without an `APP0` segment. |
| `JPEGHEAD_DUPLICATE_APP0` | 27 | More than one `APP0` segment appears in the file. |
| `JPEGHEAD_APP0_ORDER` | 28 | `APP0` appears after another segment. |
| `JPEGHEAD_BAD_DQT` | 29 | `DQT` payload length, info byte or table id uniqueness is invalid. |
| `JPEGHEAD_BAD_DHT` | 30 | `DHT` payload length, info byte or count sum is invalid. |
| `JPEGHEAD_EMPTY_SCAN` | 31 | Scan header is followed immediately by a marker other than `RST`. |

## Tests

- `jpeghead_rules_test`: pinned codes, `SOF0` and `SOF2` acceptance, `info` zeroing, `SOI`/`EOI`,
  trailing data, `APP0`, `APP1..APP15`, `COM`, disallowed markers, `DRI`, frame checks, `DQT`/`DHT`
  requirement, `SOS` component checks and `RST0..RST7` rules.
- `jpeghead_tables_test`: `APP0` count and order, `DQT` and `DHT` table layout, `DRI` length 4, empty
  scan data, `SOF0` partial scans, scan before frame/`DQT`/`DHT`, short `APP0`, first byte not `FF`,
  and 0- and 4-component scans.
- `jpeghead_limits_test`: length 0, 1, 1,048,576, 1,048,577; width and height 0, 1, 4,096, 4,097;
  segment length 1, 2, 65,535 and past EOF; fill bytes 16 and 17; `SOF2` scan count 64 and 65.
- `jpeghead_truncate_test`: cuts a valid `SOF0` file and a valid `SOF2` file at every byte position.
- `jpeghead_fuzz`: checks no read outside the span, zeroed `info` on refusal, and `SOI`, `EOI` and
  bounded dimensions on acceptance.
