#include <string.h>

#include "systems/outside/d1/d1_row/src/d1_row_part.h"

bool d1_row_brand_usable(const d1_brand_row *brand) {
    return brand->brand >= 1 && brand->brand <= D1_BRANDS_MAX && brand->name_bytes <= D1_BRAND_NAME_MAX &&
           brand->url_bytes <= D1_BRAND_URL_MAX;
}

bool d1_row_brand_slot(const d1_row_scope *scope, const uint8_t ident[D1_ID_BYTES], uint8_t *slot) {
    size_t count = scope->count < D1_BRANDS_MAX ? scope->count : D1_BRANDS_MAX;
    if (scope->brands == NULL) return false;
    for (size_t index = 0; index < count; index++) {
        const d1_brand_row *brand = &scope->brands[index];
        if (d1_row_brand_usable(brand) && memcmp(brand->outside, ident, D1_ID_BYTES) == 0) {
            *slot = brand->brand;
            return true;
        }
    }
    return false;
}
