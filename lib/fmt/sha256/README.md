# lib/fmt/sha256: the SHA-256 of a byte string

`sha256_of(bytes, len, out)` writes the SHA-256 (FIPS 180-4) of `bytes[0..len)` to `out[0..32)` over the gate's mbedTLS;
false for a NULL `out`, a NULL `bytes` with a length, or an mbedTLS failure. It is the name the blob driver
(`lib/drv/blobs`) gives content, so a module can name a blob it streamed without reading it back. Tests in `tests/`:
the NIST short and long examples (empty, `abc`, the 448-bit two-block message, a million `a`), a one-byte change and the refused arguments.
