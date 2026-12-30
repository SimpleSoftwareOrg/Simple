#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/mod/landing/catalog/landing_checks.h"

static const char *const forms[] = {[LANDING_WORD_ITEM] = "item-", [LANDING_WORD_PR] = "pr-", [LANDING_WORD_PUSH] = "push-"};

static bool number_of(core_str_t text, uint64_t *number) {
    uint64_t read = 0;
    if (text.len == 0 || text.ptr[0] == '0' || !core_parse_u64(text, &read) || read > INT64_MAX) return false;
    *number = read;
    return true;
}

bool landing_word_read(core_str_t text, uint8_t *kind, uint64_t *number) {
    for (uint8_t form = LANDING_WORD_ITEM; form <= LANDING_WORD_PUSH; form++) {
        core_str_t start = core_str_from_cstr(forms[form]);
        if (!core_str_starts_with(text, start)) continue;
        if (!number_of((core_str_t){text.ptr + start.len, text.len - start.len}, number)) return false;
        *kind = form;
        return true;
    }
    return false;
}
