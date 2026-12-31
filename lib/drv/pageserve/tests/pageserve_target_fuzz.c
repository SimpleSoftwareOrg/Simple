#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"

enum { TARGET_FUZZ_ROOM = 1024, TARGET_FUZZ_QUERY = 8192, TARGET_FUZZ_FRONTS = 8 };

static void pageserve_target_require(bool holds) {
    if (!holds) abort();
}

static webhead_bytes pageserve_target_bytes(const char *text, size_t len) {
    webhead_bytes bytes = {.bytes = NULL, .len = len};
    memcpy(&bytes.bytes, &text, sizeof bytes.bytes);
    return bytes;
}

static void pageserve_target_put(core_buf_t *text, const char *name, core_str_t value) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_str(text, value);
}

static size_t pageserve_target_write(const pageserve_target *target, char *room, size_t capacity) {
    core_buf_t text;
    if (!core_buf_init(&text, room, capacity)) return 0;
    pageserve_target_put(&text, "at=", (core_str_t){.ptr = target->address, .len = target->address_len});
    pageserve_target_put(&text, "&from=", (core_str_t){.ptr = target->from, .len = target->from_len});
    pageserve_target_put(&text, "&holds=", (core_str_t){.ptr = target->holds, .len = target->holds_len});
    if (target->was_len > 0) pageserve_target_put(&text, "&was=", (core_str_t){.ptr = target->was, .len = target->was_len});
    core_buf_put_str(&text, core_str_from_cstr("&wide="));
    core_buf_put_u64(&text, target->wide);
    core_buf_put_str(&text, core_str_from_cstr("&line="));
    core_buf_put_u64(&text, target->line);
    core_buf_put_str(&text, core_str_from_cstr(target->ground ? "&ground=1" : "&ground=0"));
    core_buf_put_str(&text, core_str_from_cstr(target->emoji ? "&emoji=1" : "&emoji=0"));
    core_buf_put_str(&text, core_str_from_cstr(target->charts ? "&charts=1" : ""));
    core_buf_put_str(&text, core_str_from_cstr(target->ahead ? "&ahead=1" : ""));
    for (uint32_t index = 0; index < target->trouble_count; index++) {
        core_buf_put_str(&text, core_str_from_cstr(index == 0 ? "&trouble=" : ","));
        core_buf_put_u64(&text, target->troubles[index]);
    }
    return core_buf_overflow(&text) ? 0 : core_buf_len(&text);
}

static void pageserve_target_limits(const pageserve_target *target) {
    pageserve_target_require(target->wide >= 200 && target->wide <= 9999);
    pageserve_target_require(target->line >= 6 && target->line <= 80);
    pageserve_target_require(target->address_len >= 1 && target->address_len <= 128 && target->address[0] == '/');
    pageserve_target_require(target->from_len <= 128 && target->holds_len <= 128 && target->trouble_count <= 8);
    for (size_t index = 0; index < target->address_len; index++) {
        pageserve_target_require(target->address[index] > ' ' && target->address[index] != '&' && target->address[index] != '%');
    }
}

static void pageserve_target_was_limits(const pageserve_target *target) {
    pageserve_target_require(target->was_len == 0 || (target->was_len % 33u == 32u && target->was_len <= 263u));
}

static webhead_bytes pageserve_target_query(const uint8_t *data, size_t size) {
    static const char *const fronts[TARGET_FUZZ_FRONTS] = {
        "", "at=/&wide=412&line=38&", "wide=412&line=38&at=/", "at=/&wide=412&line=38&from=/", "at=/&wide=412&line=38&trouble=",
        "at=/&wide=412&line=38&holds=p3.9f2c0d1e2a3b4c5d.", "at=/&wide=412&line=38&emoji=",
        "at=/&wide=412&line=38&was=0123456789abcdef0123456789abcdef."};
    static char query[TARGET_FUZZ_QUERY];
    const char *front = fronts[size == 0 ? 0 : data[0] % TARGET_FUZZ_FRONTS];
    size_t start = strlen(front);
    size_t count = size == 0 ? 0 : size - 1u;
    if (count > sizeof query - start) count = sizeof query - start;
    memcpy(query, front, start);
    if (count > 0) memcpy(query + start, data + 1, count);
    return pageserve_target_bytes(query, start + count);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static pageserve_target first;
    static pageserve_target again;
    static char text[TARGET_FUZZ_ROOM];
    size_t len;
    if (!pageserve_query_read(pageserve_target_query(data, size), &first)) return 0;
    pageserve_target_limits(&first);
    pageserve_target_was_limits(&first);
    len = pageserve_target_write(&first, text, sizeof text);
    pageserve_target_require(len > 0);
    pageserve_target_require(pageserve_query_read(pageserve_target_bytes(text, len), &again));
    pageserve_target_require(memcmp(&first, &again, sizeof first) == 0);
    return 0;
}
