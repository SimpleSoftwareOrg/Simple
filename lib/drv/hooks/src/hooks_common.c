#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hooks/src/hooks_internal.h"

static bool hooks_path_byte_ok(uint8_t byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '/' || byte == '_' || byte == '-';
}

static bool hooks_path_ok(hooks_bytes_t path) {
    if (path.bytes == NULL || path.length < 1 || path.length > HOOKS_PATH_BYTES_MAX) return false;
    if (path.bytes[0] != '/') return false;
    for (size_t index = 0; index < path.length; index++) {
        if (!hooks_path_byte_ok(path.bytes[index])) return false;
    }
    return true;
}

bool hooks_config_ok(const hooks_config_t *config) {
    if (config == NULL) return false;
    if (!hooks_path_ok(config->page_path)) return false;
    return hooks_path_ok(config->instagram_path);
}

bool hooks_bytes_valid(hooks_bytes_t value) {
    return value.bytes != NULL || value.length == 0;
}

hooks_product_t hooks_product_of(hooks_route_t route) {
    if (route == HOOKS_ROUTE_DELIVERY_PAGE || route == HOOKS_ROUTE_HANDSHAKE_PAGE) return HOOKS_PRODUCT_PAGE;
    if (route == HOOKS_ROUTE_DELIVERY_INSTAGRAM || route == HOOKS_ROUTE_HANDSHAKE_INSTAGRAM) return HOOKS_PRODUCT_INSTAGRAM;
    return HOOKS_PRODUCT_NONE;
}

bool hooks_route_is_delivery(hooks_route_t route) {
    return route == HOOKS_ROUTE_DELIVERY_PAGE || route == HOOKS_ROUTE_DELIVERY_INSTAGRAM;
}
