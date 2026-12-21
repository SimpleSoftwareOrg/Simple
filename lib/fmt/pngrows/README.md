# lib/fmt/pngrows: PNG frame reader with RGB rows

`pngrows_info` reads the PNG signature and the first `IHDR` chunk and returns the frame width and height.
`pngrows_read` validates the whole PNG in one contiguous span, inflates the concatenated `IDAT` data and
delivers each decoded row to a caller sink as `3 * width` 8-bit RGB bytes. The row index starts at zero.
Alpha is dropped for colour type 6 (RGBA). The module uses static memory only, allocates nothing and has
no writable static data. It depends on `//lib/fmt/inflate:inflate` and changes that module in no way.

## API

| Declaration | Meaning |
|---|---|
| `PNGROWS_WIDTH_MAX` | 4096 |
| `PNGROWS_HEIGHT_MAX` | 4096 |
| `PNGROWS_IDAT_MAX` | 1,048,576 bytes of concatenated `IDAT` payload |
| `PNGROWS_CHANNELS_MAX` | 4 |
| `PNGROWS_ROW_MAX` | 16,385 bytes: one filter byte plus 4096 RGBA pixels |
| `pngrows_info_t` | `width` and `height` |
| `pngrows_sink_fn` | `bool (*)(void *context, uint32_t row, const uint8_t *rgb, size_t length)` |
| `pngrows_request_t` | `sink`, `context`, `inflate_code` |
| `pngrows_work_t` | `inflate_state`, `idat[1048576]`, `row_a[16385]`, `row_b[16385]` |
| `pngrows_info(bytes, length, info)` | Reads only the signature and `IHDR`, returns `PNGROWS_OK` and sets width and height |
| `pngrows_read(bytes, length, work, request)` | Parses, inflates and filters all rows, calling `sink` once per row in order |

The sink returns true to accept a row and false to stop the read. On `PNGROWS_SINK_REFUSED`, no further
rows are delivered. `inflate_code` is set to `INFLATE_OK` before parsing; it is set to the result of
`inflate_stream` when inflation runs. Refusals found before inflation leave it `INFLATE_OK`.

## Accepted forms and checks

- Signature: `89 50 4E 47 0D 0A 1A 0A`.
- Every chunk has a big-endian length at most `0x7FFFFFFF` and a CRC-32 over type and data. The CRC uses
  the PNG polynomial `0xEDB88320` (reflected), start `0xFFFFFFFF`, final xor `0xFFFFFFFF`, not CRC-32C.
- `IHDR` is the first chunk, has length 13, bit depth 8, colour type 2 (RGB) or 6 (RGBA), compression 0,
  filter method 0, no interlace, width 1..4096 and height 1..4096.
- At least one `IDAT` chunk is required and all `IDAT` chunks are consecutive.
- Ancillary chunks (critical flag bit 5 set in the first type byte) are skipped.
- `PLTE` and unknown critical chunks are refused.
- `IEND` has length 0 and is the last chunk; bytes after it are refused.
- The decompressed byte count must be exactly `height * (1 + width * channels)` where channels is 3 for
  RGB and 6 is 4 for RGBA.
- Each scanline starts with filter type 0 (None), 1 (Sub), 2 (Up), 3 (Average) or 4 (Paeth); other values
  are refused.

## Limits

- Width and height: 1..4096.
- Concatenated `IDAT`: at most 1,048,576 bytes.
- Row buffer: 16,385 bytes each, two row buffers are in `pngrows_work_t`.
- `sizeof(pngrows_work_t)` is 1,115,368 bytes: `inflate_state` 34,016, `idat` 1,048,576,
  `row_a` 16,385, `row_b` 16,385, plus 6 bytes of alignment padding.
- The inflate output cap is 67,108,864 bytes. A 4096x4096 RGBA stream has 67,112,960 decompressed bytes,
  which is 4,096 bytes over that cap, so its read fails with `PNGROWS_BAD_SIZE`; its header is accepted.

## Result codes

| Constant | Number | Meaning |
|---|---|---|
| `PNGROWS_OK` | 0 | All rows were delivered and accepted. |
| `PNGROWS_BAD_SIGNATURE` | 1 | The eight signature bytes are not the PNG signature. |
| `PNGROWS_TRUNCATED` | 2 | The input ends inside the signature, a chunk header, chunk data or chunk CRC. |
| `PNGROWS_BAD_CHUNK_LENGTH` | 3 | A chunk length is above `0x7FFFFFFF`. |
| `PNGROWS_BAD_CRC` | 4 | A chunk CRC-32 does not match its type and data. |
| `PNGROWS_IHDR_NOT_FIRST` | 5 | The first chunk is not `IHDR`, or an `IHDR` appears later. |
| `PNGROWS_BAD_IHDR_LENGTH` | 6 | The `IHDR` data length is not 13. |
| `PNGROWS_BAD_WIDTH` | 7 | Width is 0 or above 4096. |
| `PNGROWS_BAD_HEIGHT` | 8 | Height is 0 or above 4096. |
| `PNGROWS_BAD_BIT_DEPTH` | 9 | Bit depth is not 8. |
| `PNGROWS_BAD_COLOR_TYPE` | 10 | Colour type is neither 2 nor 6. |
| `PNGROWS_BAD_COMPRESSION` | 11 | Compression method is not 0. |
| `PNGROWS_BAD_FILTER_METHOD` | 12 | Filter method is not 0. |
| `PNGROWS_BAD_INTERLACE` | 13 | Interlace method is not 0. |
| `PNGROWS_UNKNOWN_CRITICAL` | 14 | An unknown critical chunk was found. |
| `PNGROWS_PLTE_REFUSED` | 15 | A `PLTE` chunk was found. |
| `PNGROWS_IDAT_NOT_CONSECUTIVE` | 16 | An `IDAT` appears after another chunk broke the `IDAT` run. |
| `PNGROWS_IDAT_TOO_LARGE` | 17 | Concatenated `IDAT` payload passes 1,048,576 bytes. |
| `PNGROWS_MISSING_IDAT` | 18 | `IEND` arrived without any `IDAT`. |
| `PNGROWS_MISSING_IEND` | 19 | The input ended after `IHDR` without `IEND`. |
| `PNGROWS_BAD_IEND_LENGTH` | 20 | The `IEND` data length is not 0. |
| `PNGROWS_TRAILING_DATA` | 21 | Bytes follow `IEND`. |
| `PNGROWS_BAD_SIZE` | 22 | The decompressed size is not exactly the expected scanline bytes, or exceeds inflate's cap. |
| `PNGROWS_BAD_FILTER` | 23 | A scanline filter type is above 4. |
| `PNGROWS_INFLATE_FAILED` | 24 | `inflate_stream` refused the zlib stream; `inflate_code` holds its code. |
| `PNGROWS_SINK_REFUSED` | 25 | The caller's row sink returned false. |
| `PNGROWS_ARG` | 26 | A required pointer argument is NULL. |

## Fixtures

`tests/fixtures/` holds the PNG files, embedded with `c_embed`. Regenerate them once from the repository
root with the command below. It uses only Python's standard `zlib` and `struct` modules. No product code
or test runs Python.

```
python3 -c '
import struct, zlib

SIG = b"\x89PNG\r\n\x1a\n"

def be32(value):
    return struct.pack(">I", value)

def chunk(kind, data):
    return be32(len(data)) + kind + data + be32(zlib.crc32(kind + data) & 0xFFFFFFFF)

def corrupt_last_crc(item):
    return item[:-1] + bytes([item[-1] ^ 1])

def ihdr_data(width, height, color_type, bit_depth=8, compression=0, filter_method=0, interlace=0):
    return struct.pack(">IIBBBBB", width, height, bit_depth, color_type, compression, filter_method, interlace)

def join(parts):
    return SIG + b"".join(parts)

def make_png(parts):
    return join(parts)

def simple_png(width, height, color_type, raw, bit_depth=8, compression=0, filter_method=0, interlace=0):
    header = chunk(b"IHDR", ihdr_data(width, height, color_type, bit_depth, compression, filter_method, interlace))
    compressed = chunk(b"IDAT", zlib.compress(raw, 9))
    return join([header, compressed, chunk(b"IEND", b"")])

def paeth(left, upper, upper_left):
    estimate = left + upper - upper_left
    distance_left = abs(estimate - left)
    distance_upper = abs(estimate - upper)
    distance_corner = abs(estimate - upper_left)
    if distance_left <= distance_upper and distance_left <= distance_corner:
        return left
    if distance_upper <= distance_corner:
        return upper
    return upper_left

def filter_row(row, previous, kind, bytes_per_pixel):
    out = bytearray([kind])
    for index, value in enumerate(row):
        left = row[index - bytes_per_pixel] if index >= bytes_per_pixel else 0
        upper = previous[index] if previous is not None else 0
        upper_left = previous[index - bytes_per_pixel] if previous is not None and index >= bytes_per_pixel else 0
        if kind == 0:
            predictor = 0
        elif kind == 1:
            predictor = left
        elif kind == 2:
            predictor = upper
        elif kind == 3:
            predictor = (left + upper) // 2
        else:
            predictor = paeth(left, upper, upper_left)
        out.append((value - predictor) & 255)
    return bytes(out)

files = {}
rgb_raw = b"\x00\x12\x34\x56"
rgba_raw = b"\x00\xAB\xCD\xEF\x80"
files["rgb_1x1.png"] = simple_png(1, 1, 2, rgb_raw)
files["rgba_1x1.png"] = simple_png(1, 1, 6, rgba_raw)

filter_rows = [
    bytes([10, 20, 30, 40, 50, 60, 70, 80, 90]),
    bytes([11, 22, 33, 44, 55, 66, 77, 88, 99]),
    bytes([12, 24, 36, 48, 60, 72, 84, 96, 108]),
    bytes([13, 26, 39, 52, 65, 78, 91, 104, 117]),
    bytes([14, 28, 42, 56, 70, 84, 98, 112, 126]),
]
filtered = b""
previous = None
for row_index, row in enumerate(filter_rows):
    filtered += filter_row(row, previous, row_index, 3)
    previous = row
filter_compressed = zlib.compress(filtered, 9)
files["filters_3x5.png"] = simple_png(3, 5, 2, filtered)
split_at = len(filter_compressed) // 3
filter_parts = [filter_compressed[:split_at], filter_compressed[split_at:2 * split_at],
                filter_compressed[2 * split_at:]]
files["split_idat.png"] = join([
    chunk(b"IHDR", ihdr_data(3, 5, 2)),
    chunk(b"IDAT", filter_parts[0]),
    chunk(b"IDAT", filter_parts[1]),
    chunk(b"IDAT", filter_parts[2]),
    chunk(b"IEND", b""),
])

first_row = b"\x00" + bytes([0x11, 0x22, 0x33]) * 1280
second_row = b"\x00" + bytes([0xCC, 0xBB, 0xAA]) * 1280
files["frame_1280x800.png"] = simple_png(1280, 800, 2, first_row * 400 + second_row * 400)

rgb_valid = files["rgb_1x1.png"]
rgb_header = chunk(b"IHDR", ihdr_data(1, 1, 2))
rgb_idat = chunk(b"IDAT", zlib.compress(rgb_raw, 9))
rgb_iend = chunk(b"IEND", b"")
files["bad_crc.png"] = join([rgb_header, corrupt_last_crc(rgb_idat), rgb_iend])
files["bad_ihdr_crc.png"] = join([corrupt_last_crc(rgb_header), rgb_idat, rgb_iend])
files["truncated.png"] = rgb_valid[:-8]
files["ancillary.png"] = join([
    rgb_header,
    chunk(b"tEXt", b"Comment\x00fixture"),
    rgb_idat,
    chunk(b"gAMA", be32(45455)),
    rgb_iend,
])
midpoint = len(zlib.compress(rgb_raw, 9)) // 2
rgb_payload = zlib.compress(rgb_raw, 9)
files["idat_nonconsecutive.png"] = join([
    rgb_header,
    chunk(b"IDAT", rgb_payload[:midpoint]),
    chunk(b"tEXt", b"K\x00V"),
    chunk(b"IDAT", rgb_payload[midpoint:]),
    rgb_iend,
])
files["plte.png"] = join([rgb_header, chunk(b"PLTE", bytes([1, 2, 3])), rgb_idat, rgb_iend])
files["unknown_critical.png"] = join([rgb_header, chunk(b"ABCD", b"xy"), rgb_idat, rgb_iend])
files["trailing.png"] = rgb_valid + b"trailing"
files["missing_idat.png"] = join([rgb_header, rgb_iend])
files["missing_iend.png"] = join([rgb_header, rgb_idat])
files["bad_iend_length.png"] = join([rgb_header, rgb_idat, chunk(b"IEND", b"\x00")])
files["bad_signature.png"] = b"\x88" + rgb_valid[1:]
files["ihdr_not_first.png"] = join([
    chunk(b"tEXt", b"K\x00V"),
    rgb_header,
    rgb_idat,
    rgb_iend,
])
files["bad_chunk_length.png"] = SIG + be32(0x80000000) + b"IHDR" + b"\x00" * 21
files["bad_ihdr_length.png"] = join([chunk(b"IHDR", b"\x00" * 12), rgb_idat, rgb_iend])
files["bad_filter.png"] = simple_png(1, 1, 2, b"\x05\x01\x02\x03")
files["short_data.png"] = simple_png(1, 1, 2, b"\x00\x01\x02")
files["long_data.png"] = simple_png(1, 1, 2, b"\x00\x01\x02\x03\x04")
files["bad_inflate.png"] = join([
    rgb_header,
    chunk(b"IDAT", b"\x00\x00"),
    rgb_iend,
])

refused_headers = {
    "bad_width_zero.png": (0, 1, 2, 8, 0, 0, 0),
    "bad_width_large.png": (4097, 1, 2, 8, 0, 0, 0),
    "bad_height_zero.png": (1, 0, 2, 8, 0, 0, 0),
    "bad_height_large.png": (1, 4097, 2, 8, 0, 0, 0),
    "bad_bit_depth.png": (1, 1, 2, 16, 0, 0, 0),
    "bad_color_type.png": (1, 1, 0, 8, 0, 0, 0),
    "bad_compression.png": (1, 1, 2, 8, 1, 0, 0),
    "bad_filter_method.png": (1, 1, 2, 8, 0, 1, 0),
    "bad_interlace.png": (1, 1, 2, 8, 0, 0, 1),
}
for name, fields in refused_headers.items():
    width, height, color_type, bit_depth, compression, filter_method, interlace = fields
    header = chunk(b"IHDR", ihdr_data(width, height, color_type, bit_depth, compression, filter_method, interlace))
    files[name] = join([header, rgb_idat, rgb_iend])

for name, data in files.items():
    with open("lib/fmt/pngrows/tests/fixtures/" + name, "wb") as handle:
        handle.write(data)
'
```

## Tests

- `pngrows_info_test`: size reads, header-only read, limits and pinned result codes, every refused header
  field and argument refusal.
- `pngrows_read_test`: 1x1 RGB, 1x1 RGBA with alpha dropped, the five scanline filters, the 1280x800
  two-colour frame, three `IDAT` chunks, skipped ancillary chunks, sink refusal at row 2 and argument
  refusal.
- `pngrows_error_test`: corrupted CRC, truncated input, trailing bytes, `PLTE`, unknown critical chunk,
  nonconsecutive `IDAT`, oversized `IDAT`, missing `IDAT` and `IEND`, bad `IEND` length, bad filter, short
  and long decompressed sizes, inflate failure with its code, bad signature, header fields and argument.
- `pngrows_fuzz`: arbitrary bytes through `pngrows_info` and `pngrows_read`, seeded with valid fixtures.
