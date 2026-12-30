#include "lib/base/core/parse.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { DISPUTED_BYTES = 1, DISPUTED_WITH_STEP_BYTES = 2 };

static bool is_letter(char byte) {
    return core_ascii_letter((unsigned char)byte);
}

static uint8_t status_of_letter(char letter) {
    static const char letters[] = {'F', 'E', 'A', 'R', 'X'};
    static const uint8_t codes[sizeof letters] = {BANK_SALE_FINISHED, BANK_SALE_ERROR, BANK_SALE_PENDING,
                                                  BANK_SALE_REFUNDED, BANK_SALE_CANCELLED};
    for (size_t place = 0; place < sizeof letters; place++) {
        if (letters[place] == letter) return codes[place];
    }
    return BANK_SALE_OTHER;
}

uint8_t viva_parse_status_code(core_str_t status_id) {
    if (status_id.ptr == NULL || status_id.len == 0) return 0;
    if (status_id.ptr[0] == 'M' &&
        (status_id.len == DISPUTED_BYTES || (status_id.len == DISPUTED_WITH_STEP_BYTES && is_letter(status_id.ptr[1])))) {
        return BANK_SALE_DISPUTED;
    }
    return status_id.len == 1 ? status_of_letter(status_id.ptr[0]) : BANK_SALE_OTHER;
}
