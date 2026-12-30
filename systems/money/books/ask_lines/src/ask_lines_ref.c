#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

_Static_assert(BOOKS_REF_BYTES <= SHA256_BYTES, "a ref is the first bytes of the digest");

void ask_lines_ref_of(core_str_t text, uint8_t ref[BOOKS_REF_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    if (text.len == 0u || text.len > ARGTEXT_BANK_REF_MAX) return;
    if (bankbook_ref_from_text(text, ref) || !sha256_of(text.ptr, text.len, digest)) return;
    memcpy(ref, digest, BOOKS_REF_BYTES);
}
