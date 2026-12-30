/* lib/fmt/hmac/hmac.h: HMAC-SHA256 (RFC 2104, test vectors RFC 4231) with a constant-time verify and a strict hex
 * decoder for the tag. Tier lib-fmt, level L3, profile pure.
 * Deps: gate//third_party/mbedtls:mbedtls (SHA-256 only; `core` is not used). Like lib/fmt/fp this module reaches the
 * gate's mbedTLS, so it is NOT a freestanding/wasm module: it builds only where that library links.
 *
 * Every function is pure apart from the mbedTLS calls: the result depends only on the input bytes, nothing is kept
 * between calls, no memory is allocated (every hash context lives on the stack) and the functions are safe to call
 * from several threads at once. Any byte value (0x00 and 0xFF included) is ordinary data; lengths are in bytes.
 * A tag is always the full 32 bytes; a truncated tag is not a tag here.
 *
 * NULL rules (as in lib/fmt/fp): a NULL `key` with kl == 0 is the empty key and a NULL `msg` with ml == 0 is the empty
 * message (neither is dereferenced). A NULL `key` with kl > 0, a NULL `msg` with ml > 0, or a NULL output or tag
 * pointer is an argument error: the function returns false and writes nothing (it does not crash).
 */
#ifndef LIB_FMT_HMAC_HMAC_H
#define LIB_FMT_HMAC_HMAC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct hmac_bytes_t {
    const uint8_t *ptr;
    size_t len;
} hmac_bytes_t;

/* Writes HMAC-SHA256(key, msg) to out[0..32) as RFC 2104 defines it with SHA-256 (block size 64): a key
 * longer than 64 bytes is replaced by its SHA-256 digest first; a shorter key is padded with zero bytes. Any key length
 * is allowed, 0 included (the empty key). Any message length is allowed, 0 included.
 *
 * Returns true on success: exactly 32 bytes written to `out`, nothing else touched. On an argument error (NULL rules
 * above) returns false and writes nothing. If a mbedTLS call fails the function returns false and the contents of
 * out[0..32) are unspecified. `out` must not overlap the inputs. */
__attribute__((warn_unused_result)) bool hmac_sha256(hmac_bytes_t key, hmac_bytes_t msg, uint8_t out[32]);

/* True only when tag is exactly HMAC-SHA256(key, msg): tag.len must be 32 and all 32 bytes must
 * match. The comparison is constant time over the 32 bytes: every byte is examined whatever the earlier bytes were,
 * with no early exit, so the running time does not depend on where the first difference is.
 *
 * False when tag.len != 32 (a shorter or longer tag, truncated tags included), when tag.ptr is NULL, on any argument
 * error of hmac_sha256 (the same NULL rules for key and msg), when the MAC cannot be computed, and on any difference.
 * Writes nothing; the inputs are only read. */
__attribute__((warn_unused_result)) bool hmac_sha256_verify(hmac_bytes_t key, hmac_bytes_t msg, hmac_bytes_t tag);

/* Decodes hex[0..n), which must be exactly 64 hexadecimal digits, into out[0..32): byte i from the digits 2i (high
 * nibble) and 2i+1 (low nibble). Each digit is 0-9, a-f or A-F; lower and upper case may be mixed. No prefix, no
 * separator, no whitespace, no terminator is read: only the n bytes given (hex need not be NUL-terminated).
 *
 * Returns true on success: exactly 32 bytes written to `out`, nothing else touched. Returns false and leaves
 * out[0..32) unchanged when n != 64, when any of the 64 characters is not a hex digit (a NUL included), or when `hex`
 * or `out` is NULL. */
__attribute__((warn_unused_result)) bool hmac_hex_decode(const char *hex, size_t n, uint8_t out[32]);

#endif
