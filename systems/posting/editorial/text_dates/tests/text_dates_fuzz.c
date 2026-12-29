#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/text_dates/text_dates.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TEXT_DATES_FUZZ_TEXT = 512 };

static void text_dates_fuzz_must(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

static void text_dates_fuzz_check(size_t size, const text_dates_out *out) {
    text_dates_fuzz_must(out->count <= 8u);
    text_dates_fuzz_must(out->looks <= (uint64_t)size * 32u + 256u);
    size_t previous_end = 0u;
    for (uint32_t index = 0u; index < out->count; index++) {
        const text_dates_hit *hit = &out->finds[index];
        text_dates_fuzz_must(hit->length > 0u);
        text_dates_fuzz_must(hit->offset <= size);
        text_dates_fuzz_must(hit->length <= size - hit->offset);
        text_dates_fuzz_must(hit->offset >= previous_end);
        for (uint32_t other = 0u; other < index; other++) {
            text_dates_fuzz_must(out->finds[other].local_day != hit->local_day);
        }
        previous_end = hit->offset + hit->length;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char raw[TEXT_DATES_FUZZ_TEXT];
    static text_dates_out first;
    static text_dates_out second;
    int32_t near_day = 0;
    if (size > sizeof raw) {
        return 0;
    }
    if (size > 0u) {
        memcpy(raw, data, size);
    }
    if (size >= sizeof near_day) {
        memcpy(&near_day, data, sizeof near_day);
    }
    text_dates_ask ask = {0};
    ask.text = (core_str_t){raw, size};
    ask.near_day = near_day;
    text_dates_find(&ask, &first);
    text_dates_find(&ask, &second);
    text_dates_fuzz_must(memcmp(&first, &second, sizeof first) == 0);
    text_dates_fuzz_check(size, &first);
    return 0;
}
