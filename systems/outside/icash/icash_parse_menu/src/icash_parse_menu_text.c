#include "lib/base/core/narrow.h"
#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

int32_t icash_parse_menu_clamp(int64_t value) {
    return core_clamp_i32(value);
}
