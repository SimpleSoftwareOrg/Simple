#include <stdlib.h>
#include <string.h>

#include "apps/desk/link/desk_link.h"
#include "lib/fmt/deskplan/address/deskaddress.h"

enum { LINK_FUZZ_PAGE = 1024, LINK_FUZZ_LINES = 300, LINK_FUZZ_LIST = 8192 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void link_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool link_fuzz_names(core_str_t line, core_str_t host) {
    if (core_str_eq(line, host)) {
        return true;
    }
    if (line.len < 3u || line.ptr[0] != '*' || host.len < line.len) {
        return false;
    }
    return memcmp(host.ptr + (host.len - line.len) + 1u, line.ptr + 1, line.len - 1u) == 0;
}

static bool link_fuzz_line_ok(core_str_t line, bool only_test) {
    size_t bad_at = 0;
    return deskaddress_host_pattern(line, &bad_at) == DESKADDRESS_GOOD && (!only_test || deskaddress_is_test_host(line));
}

static bool link_fuzz_model(core_str_t hosts, core_str_t host, bool only_test) {
    size_t start = 0;
    uint32_t lines = 0;
    bool named = false;
    for (size_t idx = 0; idx <= hosts.len; idx++) {
        if (idx < hosts.len && hosts.ptr[idx] != '\n') {
            continue;
        }
        core_str_t line = {hosts.ptr + start, idx - start};
        if (idx == hosts.len && line.len == 0u) {
            break;
        }
        if (!link_fuzz_line_ok(line, only_test)) {
            return false;
        }
        named = named || link_fuzz_names(line, host);
        lines++;
        start = idx + 1u;
    }
    return named && lines <= DESK_LINK_HOST_LINES_MOST;
}

static void link_fuzz_page(core_str_t path) {
    static char text[LINK_FUZZ_PAGE];
    static deskplan_start_t start = {.host = "form.test.example", .host_len = 17u};
    core_buf_t out;
    uint32_t quotes = 0;
    start.path_len = path.len < DESKPLAN_PATH_MAX ? (uint16_t)path.len : (uint16_t)DESKPLAN_PATH_MAX;
    memcpy(start.path, path.ptr, start.path_len);
    link_fuzz_require(core_buf_init(&out, text, sizeof text));
    if (!desk_link_page(&out, &start)) {
        return;
    }
    for (size_t idx = 0; idx < core_buf_str(&out).len; idx++) {
        quotes += text[idx] == '"' ? 1u : 0u;
    }
    link_fuzz_require(quotes == 2u);
}

static core_str_t link_fuzz_lines(const uint8_t *data, size_t size) {
    static const char *const lines[] = {"form.test.example", "*.test.example", "house.example", "*.house.example", "", "FORM.test.example",
                                        "xtest.example", "*.form.test.example"};
    static char text[LINK_FUZZ_LIST];
    core_buf_t out;
    link_fuzz_require(core_buf_init(&out, text, sizeof text));
    for (size_t idx = 0; idx < size && idx < LINK_FUZZ_LINES; idx++) {
        core_buf_put_str(&out, core_str_from_cstr(lines[data[idx] & 7u]));
        core_buf_put_str(&out, core_str_from_cstr((data[idx] & 128u) != 0u && idx + 1u == size ? "" : "\n"));
    }
    link_fuzz_require(!core_buf_overflow(&out));
    return core_buf_str(&out);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char *const names[] = {"form.test.example", "a.form.test.example", "house.example", "test.example"};
    size_t bad_at = 0;
    if (size < 2u) {
        return 0;
    }
    core_str_t rest = {(const char *)data + 1, size - 1u};
    core_str_t host = core_str_from_cstr(names[(data[0] >> 1u) & 3u]);
    link_fuzz_require(deskaddress_host(host, &bad_at) == DESKADDRESS_GOOD);
    bool only_test = (data[0] & 1u) != 0u;
    link_fuzz_page(rest);
    rest = (data[0] & 8u) != 0u ? link_fuzz_lines(data + 1, size - 1u) : rest;
    link_fuzz_require(desk_link_host_ok(rest, host, only_test) == link_fuzz_model(rest, host, only_test));
    return 0;
}
