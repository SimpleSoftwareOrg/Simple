#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

enum { KEYSERVE_FUZZ_TEXT = 96 };

static void keyserve_address_require(bool holds) {
    if (!holds) abort();
}

static void keyserve_address_fixed(const keyserve_address *address, const uint8_t *data, size_t size) {
    static const char *const places[] = {[KEYSERVE_ROUTE_SCREEN] = "/keys/screen",
                                         [KEYSERVE_ROUTE_SCREEN_AGAIN] = "/keys/screen/again",
                                         [KEYSERVE_ROUTE_SHELL] = "/keys/shell.js"};
    keyserve_address_require(address->number == 0 && address->change == 0);
    if (address->route < KEYSERVE_ROUTE_SCREEN) return;
    keyserve_address_require(strlen(places[address->route]) == size && memcmp(places[address->route], data, size) == 0);
}

static size_t keyserve_address_write(const keyserve_address *address, char *out, size_t capacity) {
    static const char *const endings[] = {[KEYSERVE_ROUTE_SET] = "", [KEYSERVE_ROUTE_BACK] = "/back", [KEYSERVE_ROUTE_REMOVE] = "/remove"};
    core_buf_t text;
    if (!core_buf_init(&text, out, capacity)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("/keys/"));
    core_buf_put_str(&text, (core_str_t){.ptr = address->run, .len = sizeof address->run});
    core_buf_put_char(&text, '/');
    core_buf_put_u64(&text, address->number);
    core_buf_put_char(&text, '/');
    core_buf_put_u64(&text, address->change);
    core_buf_put_str(&text, core_str_from_cstr(endings[address->route]));
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint8_t nothing[1] = {0};
    char text[KEYSERVE_FUZZ_TEXT];
    keyserve_address address = keyserve_address_read((webhead_bytes){.bytes = size == 0 ? nothing : data, .len = size});
    keyserve_address_require(address.route <= KEYSERVE_ROUTE_SHELL);
    if (!keyserve_changes_a_key(address.route)) {
        keyserve_address_fixed(&address, data, size);
        return 0;
    }
    keyserve_address_require(keyserve_address_write(&address, text, sizeof text) == size);
    keyserve_address_require(memcmp(text, data, size) == 0);
    return 0;
}
