#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

static bool is_letter(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

static uint8_t status_of_letter(char letter) {
    switch (letter) {
    case 'F': return BANK_SALE_FINISHED;
    case 'E': return BANK_SALE_ERROR;
    case 'A': return BANK_SALE_PENDING;
    case 'R': return BANK_SALE_REFUNDED;
    case 'X': return BANK_SALE_CANCELLED;
    default: return BANK_SALE_OTHER;
    }
}

uint8_t viva_parse_status_code(core_str_t status_id) {
    if (status_id.ptr == NULL || status_id.len == 0) return 0;
    if (status_id.ptr[0] == 'M' && (status_id.len == 1 || (status_id.len == 2 && is_letter(status_id.ptr[1])))) {
        return BANK_SALE_DISPUTED;
    }
    return status_id.len == 1 ? status_of_letter(status_id.ptr[0]) : BANK_SALE_OTHER;
}
