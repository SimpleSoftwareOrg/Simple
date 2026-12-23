#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/tlshello/tlshello.h"

static tlshello_facts g_fuzz_whole;
static tlshello_facts g_fuzz_part;

static bool fuzz_is_name_byte(unsigned char val) {
    if (val >= 'a' && val <= 'z') {
        return true;
    }
    if (val >= 'A' && val <= 'Z') {
        return true;
    }
    if (val >= '0' && val <= '9') {
        return true;
    }
    return val == '-' || val == '.';
}

static void fuzz_check_facts(tlshello_result res, const tlshello_facts *facts, size_t len) {
    size_t idx;
    if (facts->used > len) {
        abort();
    }
    if (res != TLSHELLO_READY) {
        return;
    }
    if (facts->why != TLSHELLO_WHY_NONE || facts->name_len == 0u || facts->name_len > TLSHELLO_NAME_MAX) {
        abort();
    }
    if (facts->name[facts->name_len] != '\0') {
        abort();
    }
    for (idx = 0; idx < facts->name_len; idx++) {
        if (!fuzz_is_name_byte((unsigned char)facts->name[idx])) {
            abort();
        }
    }
    if (!tlshello_asks(facts, (core_str_t){facts->name, facts->name_len})) {
        abort();
    }
}

static void fuzz_check_same_ready(const tlshello_facts *left, const tlshello_facts *right) {
    if (left->used != right->used || left->name_len != right->name_len) {
        abort();
    }
    if (left->why != right->why || left->encrypted != right->encrypted) {
        abort();
    }
    if (memcmp(left->name, right->name, left->name_len + 1u) != 0) {
        abort();
    }
}

static void fuzz_check_prefix(const unsigned char *data, size_t part_len, tlshello_result whole_res) {
    tlshello_result part_res = tlshello_read(data, part_len, &g_fuzz_part);
    fuzz_check_facts(part_res, &g_fuzz_part, part_len);
    if (part_res == TLSHELLO_MORE) {
        return;
    }
    if (part_res != whole_res) {
        abort();
    }
    if (part_res == TLSHELLO_REFUSED && g_fuzz_part.why != g_fuzz_whole.why) {
        abort();
    }
    if (part_res == TLSHELLO_READY) {
        fuzz_check_same_ready(&g_fuzz_part, &g_fuzz_whole);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    tlshello_result whole_res = tlshello_read(data, size, &g_fuzz_whole);
    fuzz_check_facts(whole_res, &g_fuzz_whole, size);
    fuzz_check_prefix(data, size / 4u, whole_res);
    fuzz_check_prefix(data, size / 2u, whole_res);
    fuzz_check_prefix(data, (size / 4u) * 3u, whole_res);
    return 0;
}
