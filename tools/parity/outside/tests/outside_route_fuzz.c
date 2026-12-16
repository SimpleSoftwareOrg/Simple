#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/parity/outside/parity_outside.h"

enum { PARTS = 2 };

static const char *const hosts[] = {"v5.icash.bg", "api.cloudflare.com", "www.vivapayments.com",
                                    "accounts.vivapayments.com", "api.vivapayments.com", "other.example.net"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void split(core_str_t bytes, core_str_t parts[PARTS]) {
    size_t start = 0;
    for (int index = 0; index < PARTS; index++) {
        const char *zero = start < bytes.len ? memchr(bytes.ptr + start, '\0', bytes.len - start) : NULL;
        size_t end = zero == NULL || index == PARTS - 1 ? bytes.len : (size_t)(zero - bytes.ptr);
        parts[index] = start < bytes.len ? (core_str_t){bytes.ptr + start, end - start} : (core_str_t){NULL, 0};
        start = end + 1u;
    }
}

static void check_route(const parity_outside_route *route, bool routed) {
    core_str_t operation = parity_outside_operation(route);
    require(route->length <= PARITY_OUTSIDE_OPERATION_BYTES);
    if (!routed) return;
    require(route->service != NULL && operation.len == route->length);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t parts[PARTS];
    parity_outside_route route;
    if (size < 1u) return 0;
    split((core_str_t){(const char *)data + 1, size - 1u}, parts);
    parity_outside_request request = {core_str_from_cstr("POST"), core_str_from_cstr(hosts[data[0] % 6u]),
                                      parts[0], parts[1]};
    check_route(&route, parity_outside_route_of(&request, ((uint32_t)data[0] >> 3u) & 7u, &route));
    return 0;
}
