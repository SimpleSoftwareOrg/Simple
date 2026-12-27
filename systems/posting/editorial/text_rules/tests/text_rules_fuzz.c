#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/text_rules/text_rules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TEXT_RULES_FUZZ_MAX = 512, TEXT_RULES_FUZZ_QUOTE = 260 };

typedef struct text_rules_fuzz_box {
    const char *const *items;
    size_t count;
} text_rules_fuzz_box;

static void text_rules_fuzz_must(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

static bool text_rules_fuzz_get_term(const void *context, size_t slot, text_rules_span *out) {
    const text_rules_fuzz_box *box = context;
    if (box == NULL || slot >= box->count) {
        return false;
    }
    out->bytes = (const uint8_t *)box->items[slot];
    out->length = strlen(box->items[slot]);
    return true;
}

static bool text_rules_fuzz_on_boundary(text_rules_span text, size_t offset) {
    size_t pos = 0;
    uint32_t point = 0;
    if (offset == text.length) {
        return true;
    }
    while (pos < text.length) {
        size_t width = text_rules_utf8_next(text, pos, &point);
        if (pos == offset) {
            return width > 0;
        }
        if (width == 0) {
            return false;
        }
        pos += width;
    }
    return false;
}

static size_t text_rules_fuzz_insert_unseen(text_rules_span text, const text_rules_answer *found, uint8_t *dest) {
    size_t start = found->match_offset;
    size_t end = start + found->match_len;
    uint32_t point = 0;
    size_t width = 0;
    size_t cut = 0;
    if (found->match_len < 2u) {
        return 0;
    }
    width = text_rules_utf8_next(text, start, &point);
    if (width == 0 || start + width >= end) {
        return 0;
    }
    cut = start + width;
    memcpy(dest, text.bytes, cut);
    dest[cut] = 0xE2u;
    dest[cut + 1u] = 0x80u;
    dest[cut + 2u] = 0x8Bu;
    memcpy(dest + cut + 3u, text.bytes + cut, text.length - cut);
    return text.length + 3u;
}

static void text_rules_fuzz_check_quote(text_rules_span text, const text_rules_answer *found) {
    static char quoted[TEXT_RULES_FUZZ_QUOTE];
    text_rules_place place = {found->match_offset, found->match_len};
    size_t bad = 0;
    size_t len = text_rules_quote(text, place, quoted, sizeof quoted);
    text_rules_fuzz_must(len < sizeof quoted);
    text_rules_fuzz_must(text_rules_utf8_validate((text_rules_span){(const uint8_t *)quoted, len}, &bad));
}

static void text_rules_fuzz_check_match(text_rules_span text, const text_rules_answer *found,
                                        const text_rules_terms *terms, bool is_price) {
    static uint8_t inserted[TEXT_RULES_FUZZ_MAX + 4u];
    text_rules_answer again;
    size_t new_len = 0;
    text_rules_fuzz_must(found->match_offset <= text.length);
    text_rules_fuzz_must(found->match_len <= text.length - found->match_offset);
    text_rules_fuzz_must(text_rules_fuzz_on_boundary(text, found->match_offset));
    text_rules_fuzz_must(text_rules_fuzz_on_boundary(text, found->match_offset + found->match_len));
    text_rules_fuzz_check_quote(text, found);
    new_len = text_rules_fuzz_insert_unseen(text, found, inserted);
    if (new_len == 0) {
        return;
    }
    if (is_price) {
        text_rules_scan_prices((text_rules_span){inserted, new_len}, &again);
    } else {
        text_rules_scan_terms(terms, (text_rules_span){inserted, new_len}, &again);
    }
    text_rules_fuzz_must(again.allowed == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char *const list[] = {"vip", "free drinks", "\xD0\xB1\xD0\xB0\xD0\xBD"};
    text_rules_fuzz_box box = {list, sizeof list / sizeof list[0]};
    text_rules_terms terms = {.context = &box, .get = text_rules_fuzz_get_term, .count = box.count};
    text_rules_span text = {data, size};
    text_rules_answer answer;
    size_t bad = 0;
    bool valid = false;
    if (size > TEXT_RULES_FUZZ_MAX) {
        return 0;
    }
    valid = text_rules_utf8_validate(text, &bad);
    text_rules_scan_terms(&terms, text, &answer);
    if (!valid) {
        text_rules_fuzz_must(answer.allowed == 0u && answer.reason == TEXT_RULES_REFUSE_INVALID_UTF8);
        return 0;
    }
    if (answer.allowed == 0u) {
        text_rules_fuzz_check_match(text, &answer, &terms, false);
    }
    text_rules_scan_prices(text, &answer);
    if (answer.allowed == 0u) {
        text_rules_fuzz_check_match(text, &answer, &terms, true);
    }
    return 0;
}
