#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/posting/editorial/editorial_rules/rules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static rules_state fuzz_state;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t lead_width(uint8_t first) {
    if (first < 0x80) {
        return 1;
    }
    if (first >= 0xC2 && first <= 0xDF) {
        return 2;
    }
    if (first >= 0xE0 && first <= 0xEF) {
        return 3;
    }
    if (first >= 0xF0 && first <= 0xF4) {
        return 4;
    }
    return 0;
}

static bool ref_second_ok(uint8_t first, uint8_t second) {
    uint8_t low = first == 0xE0 ? 0xA0 : (first == 0xF0 ? 0x90 : 0x80);
    uint8_t high = first == 0xED ? 0x9F : (first == 0xF4 ? 0x8F : 0xBF);
    return second >= low && second <= high;
}

static size_t ref_utf8_step(const uint8_t *bytes, size_t length, size_t offset) {
    size_t width = lead_width(bytes[offset]);
    if (width == 0 || width > length - offset) {
        return 0;
    }
    if (width == 1) {
        return 1;
    }
    if (!ref_second_ok(bytes[offset], bytes[offset + 1u])) {
        return 0;
    }
    for (size_t index = 2; index < width; index++) {
        if (bytes[offset + index] < 0x80 || bytes[offset + index] > 0xBF) {
            return 0;
        }
    }
    return width;
}

static bool ref_utf8_valid(const uint8_t *bytes, size_t length) {
    size_t offset = 0;
    while (offset < length) {
        size_t width = ref_utf8_step(bytes, length, offset);
        if (width == 0) {
            return false;
        }
        offset += width;
    }
    return true;
}

static void init_fuzz_state(void) {
    static const uint8_t cyr_term[] = {0xD0, 0xB1, 0xD0, 0xB0, 0xD0, 0xBD};
    rules_cadence_set channel = {.channel = 1, .max_per_day = 2, .forbid_prices = 1};
    rules_state_init(&fuzz_state);
    require(rules_apply_cadence(&fuzz_state, &channel) == RULES_OK);
    require(rules_apply_term_add(&fuzz_state, (const uint8_t *)"bad", 3) == RULES_OK);
    require(rules_apply_term_add(&fuzz_state, cyr_term, sizeof cyr_term) == RULES_OK);
}

static void check_answer_bounds(const rules_text_answer *answer, size_t length, bool valid_utf8) {
    if (!valid_utf8) {
        require(answer->allowed == 0u);
        require(answer->reason == RULES_REFUSE_INVALID_UTF8);
        require(answer->term_len == 0u);
        return;
    }
    require(answer->reason != RULES_REFUSE_INVALID_UTF8);
    if (answer->allowed == 0u) {
        require(answer->match_offset <= length);
        require(answer->match_len <= length - answer->match_offset);
        if (answer->reason == RULES_REFUSE_RESTRICTED_TERM) {
            require(answer->term_len >= 1u && answer->term_len <= RULES_TERM_BYTES_MAX);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rules_text_answer answer;
    rules_post_text_req req = {.bytes = data, .length = size, .channel = 1};
    bool valid_utf8 = ref_utf8_valid(data, size);
    init_fuzz_state();
    if (size > 0) {
        uint8_t add_res = rules_apply_term_add(&fuzz_state, data, size > 64 ? 64 : size);
        require(add_res <= RULES_REFUSE_BAD_INPUT);
    }
    rules_check_text(&fuzz_state, data, size, &answer);
    check_answer_bounds(&answer, size, valid_utf8);
    rules_check_prices(data, size, &answer);
    check_answer_bounds(&answer, size, valid_utf8);
    rules_check_post_text(&fuzz_state, &req, &answer);
    check_answer_bounds(&answer, size, valid_utf8);
    return 0;
}
