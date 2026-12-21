# lib/fmt/pixcheck: region hash and crop comparison for screen checks

`pixcheck` implements the two local checks of `docs/posting/playbooks.md` section 4 over rows of 8-bit RGB pixels.
It does no allocation, no I/O, and keeps no writable static data. The run state lives in caller-owned `pixcheck_run`.
The only external dependency is mbedTLS SHA-256 (`gate//third_party/mbedtls:mbedtls`) for the hash check.

## Interface

- `pixcheck_begin(run, request)`: validates one request and starts a run. The run is reset first, so a previously
  refused or finished run may be started again.
- `pixcheck_feed(run, row)`: feeds one frame row by its zero-based row index and its pointer to `3 * frame_width`
  RGB bytes. Rows outside the rectangle are accepted and ignored. Rows must arrive in order from `0`.
- `pixcheck_end(run, result)`: finishes the run and writes a `pixcheck_result`. Calling it again on a finished run
  writes the same fields and returns `PIXCHECK_OK`.
- `pixcheck_digest_equal(digest, expected)`: compares two 32-byte digests in constant time over all 32 bytes.
  Every byte is examined; there is no early exit at the first difference. NULL arguments return `false`.

The request struct `pixcheck_request` holds frame width and height, the rectangle `rect` (`left`, `top`, `width`,
`height`), `kind` (`PIXCHECK_KIND_HASH` or `PIXCHECK_KIND_CROP`), and for crop the `reference` bytes,
`reference_len`, per-channel `delta` (`0..255`, a `uint8_t`) and `tol_pct` (`0..100`).
The row struct is `pixcheck_row`; the result struct is `pixcheck_result`.

`pixcheck_run` is 224 bytes. The public struct fields are internal run state; callers allocate the run and pass it
back unchanged to `pixcheck_feed` and `pixcheck_end`.

## Hash check

For `PIXCHECK_KIND_HASH` the run is the SHA-256 digest of exactly the rectangle's pixels as RGB bytes:
for each row from the rectangle's top to its bottom, each pixel from the rectangle's left to its right, the three
channel bytes in RGB order. No header, length, row padding, or pixel outside the rectangle is hashed.
`result.digest` holds the 32-byte digest; `result.differing` is `0` and `result.match` is `false`.

## Crop check

For `PIXCHECK_KIND_CROP`, `reference` must hold exactly `width * height * 3` RGB bytes in the same row-major order:
top to bottom, each row left to right. A pixel differs when any of its three channels differs in absolute value
from the reference channel by more than `delta`. The run counts differing pixels and matches when:

`differing * 100 <= tol_pct * width * height`

The multiplication uses 64-bit unsigned arithmetic and the comparison is inclusive.
`result.differing` is the differing pixel count and `result.match` is that comparison's outcome.
`result.digest` is zeroed for crop runs.

## Limits

| Item | Limit |
|---|---|
| Frame width, frame height | at most `4096` each |
| Frame dimensions zero | allowed in the request; no non-empty rectangle fits, so refused `RECT` |
| Rectangle | non-empty, `left + width <= frame_width`, `top + height <= frame_height`, no overflow |
| Rectangle pixels | at most `4096 * 4096` |
| Reference length (crop) | exactly `width * height * 3` bytes |
| `delta` | `0..255` (field is `uint8_t`) |
| `tol_pct` | `0..100` |
| Digest bytes | `32` |
| Run type size | `224` bytes |

A verified request can reference rows through `frame_height - 1`; ending after the rectangle's last row
(`top + height - 1`) is enough and later frame rows need not be fed. Feeding after end is refused `ROW_ORDER`.

## Result codes

Every call returns a `pixcheck_code`. Once any call refuses a run, the run stays refused: later feed and end calls
return the same code and do not modify the result struct.

| Code | Number | Meaning |
|---|---|---|
| `PIXCHECK_OK` | 0 | Accepted / finished successfully |
| `PIXCHECK_REFUSED_NULL` | 1 | NULL `run`, `request`, `row`, `row->bytes`, `result`, or crop `reference` |
| `PIXCHECK_REFUSED_FRAME` | 2 | Frame width or height is over `4096` |
| `PIXCHECK_REFUSED_RECT` | 3 | Rectangle is empty, starts outside the frame, or extends past the frame |
| `PIXCHECK_REFUSED_REFERENCE` | 4 | Crop `reference_len` is not exactly `width * height * 3` |
| `PIXCHECK_REFUSED_TOLERANCE` | 5 | Crop `tol_pct` is over `100` |
| `PIXCHECK_REFUSED_ROW_ORDER` | 6 | Row index is out of order, repeated, outside the frame, or fed after end |
| `PIXCHECK_REFUSED_ROW_EARLY` | 7 | `pixcheck_end` before the rectangle's last row was fed |
| `PIXCHECK_REFUSED_KIND` | 8 | `kind` is neither `PIXCHECK_KIND_HASH` nor `PIXCHECK_KIND_CROP` |
| `PIXCHECK_REFUSED_HASH` | 9 | mbedTLS SHA-256 returned an error while hashing |

Check order in `pixcheck_begin`: NULL pointer, frame size, rectangle, kind, then for crop: tolerance, reference
pointer, reference length. For hash runs, `reference`, `reference_len`, `delta`, and `tol_pct` are ignored.
On refusal `pixcheck_end` writes nothing to the caller's result.

## Layout

- `pixcheck.h`: public types, codes, limits, and the three calls plus digest compare.
- `src/pixcheck.c`: validation, run state, row hashing and comparison, and SHA-256 context copying.
- `tests/pixcheck_hash_test.c`: known 2x2 digest, edges and corners, ignored pixels, early end, full 1280x800 frame,
  and digest comparison.
- `tests/pixcheck_crop_test.c`: delta equality and `delta + 1`, delta extremes, tolerance zero and boundaries,
  rectangle offset alignment, and full 1280x800 frame.
- `tests/pixcheck_refusal_test.c`: pinned limits, sizes and codes, every refusal, refused-run persistence, and
  untouched results.
- `tests/pixcheck_fuzz.c`: fuzz target over arbitrary bytes driving begin, ordered or arbitrary rows, and end.
