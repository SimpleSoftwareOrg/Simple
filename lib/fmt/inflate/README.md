# lib/fmt/inflate: zlib stream decompression

`inflate_stream` decodes one complete zlib stream (RFC 1950) that wraps one deflate stream (RFC 1951) into a
caller-owned sink. It uses static memory only: no allocation, no recursion, no variable-length arrays and no
writable static data. The caller owns `inflate_state` and passes a request with one contiguous input span.

## API

| Declaration | Meaning |
|---|---|
| `inflate_state` | Caller-owned state with the 32,768-byte window, two Huffman tables and counters (34,016 bytes). No caller pointer is kept between calls. |
| `inflate_request` | `input`, `input_length`: zlib stream (NULL only with length 0). `output_limit`: max output. `sink`, `context`: receiver. |
| `inflate_sink_fn` | Called with at most 32,768 bytes per call. Returning true accepts the chunk; false refuses it. |
| `inflate_stream(state, request)` | Resets `state` and decodes the stream. Returns one result code. An empty stream calls the sink zero times. |

The output cap is checked before each output byte or copied run. Output of exactly `output_limit` bytes passes;
one byte more returns `INFLATE_TOO_LONG`. `output_limit` may be at most 67,108,864 bytes; above that returns
`INFLATE_ARG`. Output is flushed in chunks of at most 32,768 bytes and again at the end of a valid stream.

## Wire format and validation

The zlib header requires CM 8, CINFO at most 7, FCHECK `(CMF * 256 + FLG) % 31 == 0`, and FDICT zero (no preset
dictionary). The deflate stream accepts stored blocks (type 0), fixed Huffman blocks (type 1) and dynamic Huffman
blocks (type 2); type 3 is `INFLATE_BAD_BLOCK`. A stored block checks LEN against the complement NLEN.

Dynamic headers check HLIT at most 286 literal/length codes, HDIST at most 32 distance codes and HCLEN at most 19
code length codes. Huffman trees may not be over-subscribed or incomplete, except the RFC 1951 single-code tree
and the empty distance tree. Literal/length symbols 286 and 287 and distance symbols 30 and 31 return
`INFLATE_BAD_CODE`, as does any bit sequence that decodes to no symbol. A back reference must use distance 1 to
32,768 and must not reach before the start of the output; otherwise it returns `INFLATE_BAD_DISTANCE`.

Deflate cannot encode a distance of 32,769: distance symbol 29 covers 24,577 to 32,768, and symbols 30 and 31 are
reserved and rejected as `INFLATE_BAD_CODE`. A distance of 32,768 with fewer than 32,768 output bytes already
produced is refused as `INFLATE_BAD_DISTANCE`.

The 4-byte big-endian Adler-32 trailer must equal the checksum of all output, otherwise `INFLATE_BAD_CHECK`. Any
bytes after the trailer return `INFLATE_TRAILING`. A stream that ends before a header, block, trailer or needed
code bit completes returns `INFLATE_TRUNCATED`.

## Result codes

| Constant | Number | Meaning |
|---|---|---|
| `INFLATE_OK` | 0 | The stream decoded and the sink accepted all output. |
| `INFLATE_TRUNCATED` | 1 | Input ended before the header, a block, the trailer or the bits a code needs. |
| `INFLATE_BAD_HEADER` | 2 | Invalid zlib header: CM, CINFO, FCHECK or FDICT. |
| `INFLATE_BAD_BLOCK` | 3 | Block type 3, or a stored length that fails the complement check. |
| `INFLATE_BAD_CODE` | 4 | Over-subscribed or incomplete code, a code that decodes to nothing, literal/length 286 or 287, distance 30 or 31. |
| `INFLATE_BAD_DISTANCE` | 5 | Back reference before the start of the output. |
| `INFLATE_BAD_CHECK` | 6 | Adler-32 trailer differs from the output checksum. |
| `INFLATE_TOO_LONG` | 7 | Output would pass the caller's output cap. |
| `INFLATE_SINK_REFUSED` | 8 | The sink returned false. |
| `INFLATE_TRAILING` | 9 | Bytes remain after the Adler-32 trailer. |
| `INFLATE_ARG` | 10 | NULL state, NULL request, NULL sink, NULL input with nonzero length, or output cap above the maximum. |

## Limits

- Window and output chunk: 32,768 bytes.
- Output cap: at most 67,108,864 bytes.
- Huffman code length: at most 15 bits.
- Dynamic literal/length symbols: at most 286. Fixed literal/length symbols: 288. Distance symbols: 32.
- Stored block payload: at most 65,535 bytes.
- Code length symbols: 19.
- Largest local array: 318 bytes for dynamic code lengths.

## Fixtures

`tests/inflate_fixtures.h` holds the compressed bytes for the tests. They were generated once with Python and its
standard `zlib` module, using the exact command below from the repository root. The custom bit writer builds
fixed and dynamic streams, malformed headers and codes, the maximum-distance stream and the mixed-block stream.
The valid `zlib.compress` and hand-built streams were checked with `zlib.decompress` when generated.

```
python3 -c '
import zlib
class BitWriter:
    def __init__(self): self.bits = []
    def bit(self, value): self.bits.append(value & 1)
    def data(self, value, count):
        for index in range(count): self.bit(value >> index)
    def code(self, value, count):
        for index in range(count - 1, -1, -1): self.bit(value >> index)
    def align(self):
        while len(self.bits) % 8: self.bit(0)
    def bytes(self):
        self.align(); result = bytearray()
        for start in range(0, len(self.bits), 8):
            value = 0
            for index in range(8):
                if self.bits[start + index]: value |= 1 << index
            result.append(value)
        return bytes(result)
LEN_BASE = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258]
LEN_EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0]
DIST_BASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577]
DIST_EXTRA = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13]
CODE_ORDER = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15]
def fixed_literal(symbol):
    if symbol <= 143: return 0x30 + symbol, 8
    if symbol <= 255: return 0x190 + symbol - 144, 9
    if symbol <= 279: return symbol - 256, 7
    return 0xC0 + symbol - 280, 8
def write_fixed(writer, symbol):
    code, width = fixed_literal(symbol); writer.code(code, width)
def find_length(length):
    for index, base in enumerate(LEN_BASE):
        top = base + ((1 << LEN_EXTRA[index]) - 1)
        if base <= length <= top or index == 28 and length == base: return 257 + index, length - base
    raise ValueError(length)
def write_length(writer, length):
    symbol, extra = find_length(length); write_fixed(writer, symbol)
    if LEN_EXTRA[symbol - 257]: writer.data(extra, LEN_EXTRA[symbol - 257])
def find_distance(distance):
    if not 1 <= distance <= 32768: raise ValueError(distance)
    for index, base in enumerate(DIST_BASE):
        top = base + ((1 << DIST_EXTRA[index]) - 1)
        if base <= distance <= top: return index, distance - base
    raise ValueError(distance)
def write_distance(writer, distance):
    symbol, extra = find_distance(distance); writer.code(symbol, 5)
    if DIST_EXTRA[symbol]: writer.data(extra, DIST_EXTRA[symbol])
def stored_block(writer, final, payload):
    writer.bit(final); writer.data(0, 2); writer.align(); length = len(payload)
    writer.data(length, 16); writer.data(length ^ 0xFFFF, 16)
    for byte in payload: writer.data(byte, 8)
def fixed_block(writer, final, payload):
    writer.bit(final); writer.data(1, 2)
    for byte in payload: write_fixed(writer, byte)
    write_fixed(writer, 256)
def simple_dynamic_block(writer, final, payload):
    writer.bit(final); writer.data(2, 2); writer.data(0, 5); writer.data(0, 5); writer.data(15, 4)
    code_lengths = [0] * 19; code_lengths[CODE_ORDER.index(0)] = 1; code_lengths[CODE_ORDER.index(2)] = 1
    for value in code_lengths: writer.data(value, 3)
    lengths = [2 if symbol in (65, 66, 67, 256) else 0 for symbol in range(257)] + [0]
    for value in lengths: writer.code(0 if value == 0 else 1, 1)
    codes = {65: 0, 66: 1, 67: 2, 256: 3}
    for byte in payload: writer.code(codes[byte], 2)
    writer.code(codes[256], 2)
def missing_code_block(writer, final):
    writer.bit(final); writer.data(2, 2); writer.data(1, 5); writer.data(0, 5); writer.data(14, 4)
    code_lengths = [0] * 18
    for symbol in (0, 1, 2, 3): code_lengths[CODE_ORDER.index(symbol)] = 2
    for value in code_lengths: writer.data(value, 3)
    lengths = [2 if symbol in (65, 66, 256, 257) else 0 for symbol in range(258)] + [1]
    for value in lengths: writer.code(value, 2)
    writer.code(0, 2); writer.code(3, 2); writer.code(1, 1)
def wrap(raw, payload):
    return bytes([0x78, 0x9C]) + raw + zlib.adler32(payload).to_bytes(4, "big")
def find_header(cmf, flg_want):
    for flg in range(256):
        if (flg & 0x20) == (flg_want & 0x20) and ((cmf << 8) | flg) % 31 == 0: return bytes([cmf, flg])
    raise ValueError(cmf)
stored_payload = b"stored block fixture payload 0123456789"
stored = zlib.compress(stored_payload, 0)
fixed_payload = b"fixed huffman block fixture payload repeated repeated repeated 0123456789"
compressor = zlib.compressobj(9, zlib.DEFLATED, 15, 8, zlib.Z_FIXED)
fixed = compressor.compress(fixed_payload) + compressor.flush()
dynamic_payload = b"".join(bytes([65 + item % 26, 48 + item % 10, 97 + (item * 7) % 26]) for item in range(150))
dynamic = zlib.compress(dynamic_payload, 9)
mixed_writer = BitWriter()
stored_block(mixed_writer, 0, b"stored data;"); fixed_block(mixed_writer, 0, b"fixed data;")
simple_dynamic_block(mixed_writer, 0, b"ABC"); fixed_block(mixed_writer, 1, b"end")
mixed = wrap(mixed_writer.bytes(), b"stored data;fixed data;ABCend")
length_writer = BitWriter(); length_writer.bit(1); length_writer.data(1, 2)
write_fixed(length_writer, ord("Q")); write_length(length_writer, 258); write_distance(length_writer, 1)
write_fixed(length_writer, 256); length_258 = wrap(length_writer.bytes(), b"Q" * 259)
distance_writer = BitWriter(); distance_writer.bit(1); distance_writer.data(1, 2)
for byte in b"WXYZ": write_fixed(distance_writer, byte)
for item in range(126): write_length(distance_writer, 258); write_distance(distance_writer, 1)
write_length(distance_writer, 256); write_distance(distance_writer, 1)
write_length(distance_writer, 4); write_distance(distance_writer, 32768); write_fixed(distance_writer, 256)
distance = wrap(distance_writer.bytes(), b"WXYZ" + b"Z" * (32768 - 4) + b"WXYZ")
empty = zlib.compress(b"", 9)
def fixed_error(rows):
    writer = BitWriter(); writer.bit(1); writer.data(1, 2)
    for kind, value in rows:
        if kind == "fixed": write_fixed(writer, value)
        elif kind == "code": writer.code(value[0], value[1])
        elif kind == "length": write_length(writer, value)
        elif kind == "distance": write_distance(writer, value)
        elif kind == "distance_code": writer.code(value, 5)
    return bytes([0x78, 0x9C]) + writer.bytes()
bad_type = BitWriter(); bad_type.bit(1); bad_type.data(3, 2)
bad_stored = BitWriter(); bad_stored.bit(1); bad_stored.data(0, 2); bad_stored.align()
bad_stored.data(3, 16); bad_stored.data(0, 16)
over = BitWriter(); over.bit(1); over.data(2, 2); over.data(0, 5); over.data(0, 5); over.data(0, 4)
for value in (1, 1, 1, 0): over.data(value, 3)
incomplete = BitWriter(); incomplete.bit(1); incomplete.data(2, 2); incomplete.data(0, 5); incomplete.data(0, 5)
incomplete.data(0, 4)
for value in (1, 0, 0, 0): incomplete.data(value, 3)
missing = BitWriter(); missing_code_block(missing, 1)
fixtures = [
    ("INFLATE_FIXTURE_STORED", stored), ("INFLATE_FIXTURE_FIXED", fixed), ("INFLATE_FIXTURE_DYNAMIC", dynamic),
    ("INFLATE_FIXTURE_MIXED", mixed), ("INFLATE_FIXTURE_LENGTH_258", length_258),
    ("INFLATE_FIXTURE_DISTANCE_32768", distance), ("INFLATE_FIXTURE_EMPTY", empty),
    ("INFLATE_FIXTURE_BAD_HEADER_CM", find_header(0x09, 0)),
    ("INFLATE_FIXTURE_BAD_HEADER_CINFO", find_header(0x88, 0)),
    ("INFLATE_FIXTURE_BAD_HEADER_FCHECK", bytes([0x78, 0x00])),
    ("INFLATE_FIXTURE_BAD_HEADER_FDICT", find_header(0x78, 0x20)),
    ("INFLATE_FIXTURE_BAD_BLOCK_TYPE", bytes([0x78, 0x9C]) + bad_type.bytes()),
    ("INFLATE_FIXTURE_BAD_BLOCK_STORED", bytes([0x78, 0x9C]) + bad_stored.bytes()),
    ("INFLATE_FIXTURE_BAD_CODE_LITERAL_286", fixed_error([("code", (0xC6, 8))])),
    ("INFLATE_FIXTURE_BAD_CODE_LITERAL_287", fixed_error([("code", (0xC7, 8))])),
    ("INFLATE_FIXTURE_BAD_CODE_DISTANCE_30", fixed_error([("fixed", 65), ("length", 3), ("distance_code", 30)])),
    ("INFLATE_FIXTURE_BAD_CODE_DISTANCE_31", fixed_error([("fixed", 65), ("length", 3), ("distance_code", 31)])),
    ("INFLATE_FIXTURE_BAD_CODE_OVER", bytes([0x78, 0x9C]) + over.bytes()),
    ("INFLATE_FIXTURE_BAD_CODE_INCOMPLETE", bytes([0x78, 0x9C]) + incomplete.bytes()),
    ("INFLATE_FIXTURE_BAD_CODE_MISSING", bytes([0x78, 0x9C]) + missing.bytes()),
    ("INFLATE_FIXTURE_BAD_DISTANCE", fixed_error([("fixed", 65), ("length", 3), ("distance", 32768)])),
    ("INFLATE_FIXTURE_BAD_DISTANCE_SMALL", fixed_error([("fixed", 65), ("length", 3), ("distance", 2)])),
    ("INFLATE_FIXTURE_BAD_CHECK", fixed[:-1] + bytes([fixed[-1] ^ 1])),
    ("INFLATE_FIXTURE_TRAILING", fixed + bytes([0x5A])),
]
lines = ["#ifndef LIB_FMT_INFLATE_TESTS_INFLATE_FIXTURES_H", "#define LIB_FMT_INFLATE_TESTS_INFLATE_FIXTURES_H", "",
         "#include <stdint.h>", ""]
for name, data in fixtures:
    lines.append("static const uint8_t " + name + "[] = {")
    for start in range(0, len(data), 16):
        chunk = data[start:start + 16]
        lines.append("    " + ", ".join("0x%02X" % byte for byte in chunk) + ("," if start + 16 < len(data) else ""))
    lines.append("};"); lines.append("")
lines.append("#endif")
print("\n".join(lines))
' > lib/fmt/inflate/tests/inflate_fixtures.h
```
