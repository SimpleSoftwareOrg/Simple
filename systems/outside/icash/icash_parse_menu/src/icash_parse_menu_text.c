#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

int32_t icash_parse_menu_clamp(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}
