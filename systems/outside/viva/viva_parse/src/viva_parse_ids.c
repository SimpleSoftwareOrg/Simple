#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/view/argcode/argcode.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { SMALL_ABOVE_CAPITAL = 32 };

bool viva_parse_iban_clean(core_str_t raw, char out[BANK_IBAN_MAX], uint8_t *length) {
    char clean[BANK_IBAN_MAX];
    size_t kept = 0;
    if (raw.ptr == NULL || raw.len > VIVA_PARSE_IBAN_RAW_MAX) return false;
    for (size_t place = 0; place < raw.len; place++) {
        unsigned char byte = (unsigned char)raw.ptr[place];
        if (byte == ' ') continue;
        if (kept == BANK_IBAN_MAX) return false;
        if (core_ascii_small(byte)) byte -= SMALL_ABOVE_CAPITAL;
        memcpy(clean + kept, &byte, sizeof byte);
        kept++;
    }
    if (!argcode_iban_valid((core_str_t){clean, kept}) || !core_narrow_u8(kept, length)) return false;
    memset(out, 0, BANK_IBAN_MAX);
    memcpy(out, clean, kept);
    return true;
}
