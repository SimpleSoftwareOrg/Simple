# lib/fmt/jpegwrite: deterministic baseline JPEG writer

`lib/fmt/jpegwrite` encodes top-down rows of 8-bit RGB pixels into a baseline JPEG byte stream
without floating point, allocation, recursion, or runtime table generation. The same inputs produce
the exact same bytes on every compiler and processor. It depends on no other module.

## API

| Declaration | Meaning |
|---|---|
| `JPEGWRITE_WIDTH_MIN` / `JPEGWRITE_WIDTH_MAX` | 1 / 4,096 |
| `JPEGWRITE_HEIGHT_MIN` / `JPEGWRITE_HEIGHT_MAX` | 1 / 4,096 |
| `JPEGWRITE_QUALITY_MIN` / `JPEGWRITE_QUALITY_MAX` | 1 / 100 |
| `JPEGWRITE_CHANNELS` | 3 (RGB) |
| `JPEGWRITE_STRIP_ROWS` | 8 rows buffered per MCU strip |
| `JPEGWRITE_ROW_BYTES_MAX` | 12,288 bytes (`3 * 4,096`) |
| `JPEGWRITE_QUANT_VALUES` | 64 entries per quantization table |
| `jpegwrite_request_t` | `width`, `height`, `quality`, `output`, `capacity` |
| `jpegwrite_work_t` | Caller-owned state: 8 RGB rows (98,304 B), two 64-byte tables, scalar state |
| `jpegwrite_begin(work, request)` | Validates request, builds tables, resets state, writes headers |
| `jpegwrite_row(work, rgb)` | Accepts one row of `3 * width` RGB bytes; flushes each 8-row strip |
| `jpegwrite_end(work, &length)` | Flushes the last strip, pads bits with 1s, writes `EOI`, returns length |

`sizeof(jpegwrite_work_t)` is 98,504 bytes on 64-bit Linux (`LP64`). Keep it in caller static or
arena storage, never on a small stack frame.

Input row buffers passed to `jpegwrite_row` must not overlap `request->output`.

## File layout

Segments appear in this fixed order with no date, comment, `APP1..15`, or program name:

1. `SOI` (`FF D8`)
2. `APP0` (`FF E0`): JFIF version 1.1, unit 0, density 1:1, thumbnail 0 by 0 (18 bytes total)
3. `DQT` (`FF DB`): table 0 (luminance) and table 1 (chrominance), 8-bit, zigzag order (134 bytes)
4. `SOF0` (`FF C0`): 8-bit precision, height, width, 3 components, 1x1 sampling (19 bytes)
5. `DHT` (`FF C4`): standard Annex K tables: DC luma, AC luma, DC chroma, AC chroma (420 bytes)
6. `SOS` (`FF DA`): 3 components mapped to DC/AC tables 0, 1, 1; `Ss=0`, `Se=63`, `Ah/Al=0` (14 bytes)
7. Entropy-coded MCUs in raster order, byte-stuffing `FF` as `FF 00`, trailing partial byte padded
   with 1-bits (and stuffed if `FF`)
8. `EOI` (`FF D9`)

Fixed overhead excluding entropy data is 609 bytes (607 bytes before the scan data plus 2-byte `EOI`).

## Arithmetic and padding

- Quantization scaling uses Annex K Tables K.1 and K.2. For `quality < 50`, `scale = 5000 / quality`;
  otherwise `scale = 200 - 2 * quality`. Each value is `(base * scale + 50) / 100`, clamped to
  `1..255`.
- Color conversion uses full-range BT.601 in 16-bit fixed point with rounding (`+ 32768`, `/ 65536`)
  and clamping to `0..255`, then level-shifted by `-128`:
  - `Y  =  19595 R + 38470 G +  7471 B`
  - `Cb = -11059 R - 21709 G + 32768 B + 128 * 65536`
  - `Cr =  32768 R - 27439 G -  5329 B + 128 * 65536`
- The 2D forward DCT uses constant integer cosine factors scaled by `16384` per axis (`8035`, `7568`,
  `6811`, `5793`, `4551`, `3135`, `1598`), with exact `int32_t` row outputs and `int64_t` column
  accumulators divided directly by `2^28 * quant` with half-away-from-zero rounding.
- DC coefficients are clamped to `-1024..1023` (differences fit category 11) and AC coefficients to
  `-1023..1023` (fit standard Annex K AC categories 1..10).
- When width or height is not a multiple of 8, the last column or last row is repeated.
- Narrowing to `uint8_t` uses a 256-byte lookup table; narrowing quantized coefficients to `int32_t`
  rebuilds bits from the bounded `uint64_t` magnitude.

## Result codes and error order

The first error recorded on `work` stays until a new `jpegwrite_begin` call resets `work`. After
`JPEGWRITE_BUFFER_TOO_SMALL`, no byte is written past `capacity`, later `jpegwrite_row` calls ignore
`rgb` and return `JPEGWRITE_BUFFER_TOO_SMALL`, and `jpegwrite_end` sets `*length = 0`. Calling
`jpegwrite_begin` again on the same `work` with a lower quality retries cleanly.

| Constant | Number | Meaning |
|---|---|---|
| `JPEGWRITE_OK` | 0 | Success. |
| `JPEGWRITE_ARG` | 1 | NULL `work`, `request`, `output`, `rgb`, or `length`. |
| `JPEGWRITE_BAD_WIDTH` | 2 | Width outside `1..4096`. |
| `JPEGWRITE_BAD_HEIGHT` | 3 | Height outside `1..4096`. |
| `JPEGWRITE_BAD_QUALITY` | 4 | Quality outside `1..100`. |
| `JPEGWRITE_BUFFER_TOO_SMALL` | 5 | Output buffer cannot hold headers, scan data, or `EOI`. |
| `JPEGWRITE_NOT_STARTED` | 6 | `jpegwrite_row` or `jpegwrite_end` called before `jpegwrite_begin`. |
| `JPEGWRITE_MISSING_ROWS` | 7 | `jpegwrite_end` called before `height` rows were supplied. |
| `JPEGWRITE_EXTRA_ROW` | 8 | More than `height` rows supplied to `jpegwrite_row`. |
| `JPEGWRITE_FINISHED` | 9 | `jpegwrite_row` or `jpegwrite_end` called after a successful `end`. |

## Tests and pinned digests

- `jpegwrite_rules_test`: pinned constants and work size, marker order, `APP0`, `SOF0`, full `DHT`
  counts and symbol arrays, `DQT` scaling across qualities `1..100`, BT.601 primary and mid-tone
  values, determinism, and `work` reuse after failure.
- `jpegwrite_roundtrip_test`: smooth `64x48` round trip (max error `<= 6` at quality 92, `<= 3` at
  quality 100), edge padding byte equivalence, 62-zero AC run before index 63 (3 ZRLs, no trailing
  EOB), byte stuffing (`FF 00`), `jpeghead_read` acceptance, and 3 pinned SHA-256 digests:
  - `1x1` pixel `(64, 128, 192)` at quality 90 (615 bytes):
    `9b4b8d2ba03935a57994e12ec0d9e132945d53f2e31810077169259df243e186`
  - `17x9` LCG noise (`seed = 0x12345678`, `seed = seed * 1664525 + 1013904223`, `seed >> 24`) at
    quality 75 (874 bytes): `468512af3d44d311d37937d6b68d06ce79aae81b0ed5352105516698b06d4882`
  - `200x120` white lines on `(220, 20, 20)` red at quality 92 (10,083 bytes):
    `921fce4cbeb1ca0ff4ebc4e6b319bedb3fc5a1e5805db8e577e799d710106d26`
- `jpegwrite_state_test`: Huffman code tables against the `DHT` counts and symbols, `NULL` row and
  length, and identical bytes after an overflow inside the scan.
- `jpegwrite_limits_test`: sizes `1`, `7`, `8`, `9`, `4096` in both directions; refusals for `0`,
  `4097`, quality `0` and `101`; buffer `exact - 1` and `exact`; header overflow and retry; missing
  and extra rows; sticky first error and NULL arguments.
- `jpegwrite_fuzz`: random dimensions (including `0`, `4096x1`, `1x4096`, `4097`), qualities,
  buffer sizes, and pixels; checks output canaries, `jpeghead_read`, and the baseline test decoder.
