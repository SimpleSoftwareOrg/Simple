# deskcrop

Makes the hash and crop check lines of a posting desk playbook and the reference crop blob and `crop_ref` field from a
screenshot PNG. It reads one PNG through `lib/fmt/pngrows`, hashes and slices the rectangle with `lib/fmt/pixcheck` and
`lib/fmt/sha256`, and stores a crop blob through `lib/io/posix_fs`. It uses static memory only and allocates nothing.

## Usage

```
deskcrop --png FILE --rect X,Y,W,H --screen NAME [--tol N] [--out DIR] [--control NAME] [--delta N]
```

Options must be separate arguments. Each option may appear once.

- `--png FILE`: the input PNG file, at most `1,048,576` bytes. The frame must be `1280x800`.
- `--rect X,Y,W,H`: decimal rectangle inside the `1280x800` frame, with `W > 0` and `H > 0`. Decimal values have no
  leading zeros except `0`.
- `--screen NAME`: a playbook name: `[a-z][a-z0-9_]{2,31}` (3 to 32 bytes). Required unless `--control` is given.
- `--tol N`: crop tolerance `0..100`, decimal with no leading zeros except `0`. Default `0`.
- `--delta N`: crop delta `0..255`, decimal with no leading zeros except `0`, default `0`; prints the delta only when
  nonzero and is refused with a `hash` line.
- `--out DIR`: an existing directory. Writes the crop blob and prints the crop check line instead of the hash line.
- `--control NAME`: a playbook name for a control. Prints the `crop_ref` field `<digest>:<tol>[:<delta>]` instead of
  a check line. With `--out DIR` it also writes the crop blob. It may be used without `--screen`. If both names are
  given, both are validated and the `--control` output is printed.

Without `--out` and `--control`, the command prints the hash check line:

```
check NAME hash X,Y,W,H <digest>
```

With `--out DIR` and no `--control`, it writes the crop blob and prints the crop check line:

```
check NAME crop X,Y,W,H <digest> <tol> [<delta>]
```

With `--control NAME`, it prints only the `crop_ref` field `<digest>:<tol>[:<delta>]`. A nonzero `--delta` is
appended after the tolerance, matching the playbook canonical writer; a delta of `0` adds nothing.

The digest is the lower-case hexadecimal SHA-256 of the rectangle's RGB bytes in row-major order, row by row from top
to bottom and three bytes per pixel. It is exactly the value the desk hashes for a `hash` check and exactly the blob's
name for a `crop` check. Alpha in an RGBA PNG is dropped by `lib/fmt/pngrows`, so an RGBA image and an RGB image with
the same pixels print the same lines.

Exit status is `0` on success and `2` on bad input or usage. On failure nothing is printed to standard output and
exactly one line is printed to standard error naming the refusal.

## Blob file

With `--out DIR`, the rectangle's RGB bytes are stored as a file named by the 64 lower-case hex digits of their SHA-256
in the existing directory `DIR`, with mode `0600`. The file holds only those RGB bytes: `W * H * 3` bytes in row-major
order. The write goes through a temporary name and a rename. If a file with that name already holds the same bytes, it
is left alone and its inode and contents are not changed. If it holds different bytes, the command refuses and leaves
it alone. No other file is written.

## Example

With invented values and an invented digest:

```
deskcrop --png capture.png --rect 240,120,400,64 --screen home_ready
check home_ready hash 240,120,400,64 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
deskcrop --png capture.png --rect 240,120,400,64 --screen home_ready --tol 3 --out blobs
check home_ready crop 240,120,400,64 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 3
deskcrop --png capture.png --rect 240,120,400,64 --control submit_btn --tol 3 --out blobs
0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef:3
```

The second command writes `blobs/0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef`.
The third command writes the blob named the same way for the control rectangle and prints its `crop_ref` field.

## Refusals

Every refusal exits with status `2` and prints one line containing one of these messages:

| Message | When |
|---|---|
| `missing arguments` | no arguments were given |
| `missing --png` | the PNG option is absent |
| `missing --rect` | the rectangle option is absent |
| `missing --screen or --control` | neither output name was given |
| `missing value for --NAME` | an option is the last argument |
| `option given twice: --NAME` | an option appears more than once |
| `empty value for --NAME` | an option value is the empty string |
| `unknown option: ARG` | an argument is not one of the six options |
| `argument text is too long` | an option name and value do not fit the error message buffer |
| `invalid --tol value` | tolerance is not a decimal from `0` to `100`, or has a leading zero |
| `invalid --delta value` | delta is not a decimal from `0` to `255`, or has a leading zero |
| `--delta requires --out or --control` | `--delta` is used with a hash line |
| `invalid --screen name` | the screen name fails the playbook name grammar |
| `invalid --control name` | the control name fails the playbook name grammar |
| `invalid --rect value` | rectangle is malformed, zero-sized, or outside `1280x800` |
| `PNG file not found` | the PNG file does not exist |
| `PNG path is not a regular file` | the PNG path is a directory or other non-regular path |
| `cannot read PNG: permission denied` | the PNG path cannot be read |
| `invalid PNG path` | the PNG path cannot be parsed |
| `cannot read PNG: invalid path` | the PNG base name is empty or longer than 64 bytes |
| `cannot open PNG directory` | the PNG directory cannot be opened |
| `cannot read PNG` | another read error occurred |
| `PNG file is larger than 1048576 bytes` | the PNG file is over `1,048,576` bytes |
| `invalid PNG` | the bytes are not a valid PNG accepted by `lib/fmt/pngrows` |
| `frame is not 1280x800` | the PNG width or height is not `1280` by `800` |
| `cannot hash rectangle` | `pixcheck_begin` refused the rectangle |
| `rectangle is too large` | the crop is over the `3,072,000` byte limit |
| `failed to hash pixel rows` | `pixcheck_feed` refused a row |
| `failed to finish hash` | `pixcheck_end` refused the run |
| `failed to hash crop` | `sha256_of` failed on the crop bytes |
| `output directory does not exist` | `--out DIR` names a missing path |
| `invalid output directory` | `--out DIR` is an invalid path |
| `cannot access output directory` | the output directory cannot be inspected |
| `output directory is not a directory` | `--out DIR` is not a directory |
| `cannot check existing blob` | an existing blob path cannot be read |
| `blob already exists with different bytes` | a different file already has the blob name |
| `cannot write blob` | writing the temporary file or rename failed |
| `cannot format output` | the output line does not fit the output buffer |
| `cannot write output` | writing standard output failed |
| `command failed` | a failure carried no more specific message |
| `invalid arguments` | the command received no usable argument pointers |

## Limits

- Input PNG: at most `1,048,576` bytes and must decode to a `1280x800` RGB or RGBA frame.
- Rectangle: inside `1280x800`, `W` and `H` above zero. Crop bytes: at most `1280 * 800 * 3 = 3,072,000`.
- Name: 3 to 32 bytes matching `[a-z][a-z0-9_]{2,31}`. Tolerance: `0..100`. Delta: `0..255`.
- The work buffer is static and holds the PNG, crop bytes, existing blob comparison bytes and the PNG decoder state.

## Tests and fixtures

The command is tested in process through its public header with a 1280x800 RGB fixture and an RGBA fixture of the same
pixels. The tests cover the hash line, the crop line, the blob bytes and name, mode `0600`, the left-alone second run,
the control `crop_ref`, RGBA equality, crop deltas `0`, `1` and `255`, every refusal, and parsing each printed line
inside a copy of `apps/desk/root/tests/desk_test_site.pb` with `playbook_parse`. `deskcrop_args_fuzz` fuzzes the
argument parser and its `--delta` option.

The fixtures under `tests/fixtures/` are made once with this command from the repository root. It uses only Python's
standard `zlib` and `struct` modules. No product code or test runs Python.

```
python3 -c '
import struct, zlib

def chunk(kind, data):
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xffffffff)

def png(width, height, color_type, row_builder):
    header = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    raw = b"".join(b"\x00" + row_builder(row_index) for row_index in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def rgb_pixel(column, row):
    red = (column * 3 + row * 5 + 7) & 255
    green = (column * 11 + row * 2 + 19) & 255
    blue = (column * 7 + row * 13 + 31) & 255
    return bytes((red, green, blue))

def rgba_pixel(column, row):
    alpha = (column + row * 3 + 41) & 255
    return rgb_pixel(column, row) + bytes((alpha,))

def rgb_row(column_count, row):
    return b"".join(rgb_pixel(column, row) for column in range(column_count))

def rgba_row(column_count, row):
    return b"".join(rgba_pixel(column, row) for column in range(column_count))

files = {
    "frame_rgb.png": png(1280, 800, 2, lambda row: rgb_row(1280, row)),
    "frame_rgba.png": png(1280, 800, 6, lambda row: rgba_row(1280, row)),
    "frame_small.png": png(64, 64, 2, lambda row: rgb_row(64, row)),
    "bad_png.png": b"\x89PNG\r\n\x1a\n\x00",
}
for name, data in files.items():
    with open("tools/deskcrop/tests/fixtures/" + name, "wb") as handle:
        handle.write(data)
'
```
