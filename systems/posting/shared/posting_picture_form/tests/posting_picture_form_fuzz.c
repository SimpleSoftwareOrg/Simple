#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_must(bool holds) {
    if (!holds) __builtin_trap();
}

static void fuzz_viber(core_str_t address, size_t base) {
    posting_picture_form_rule rule = {.formats = 1u, .service = 2u};
    uint8_t why = posting_picture_form_check(&rule, address);
    fuzz_must(why != POSTING_PICTURE_FORM_SETTING);
    fuzz_must((why == POSTING_PICTURE_FORM_OK) == posting_picture_form_is_jpeg(address));
    if (why == POSTING_PICTURE_FORM_OK) fuzz_must(memchr(address.ptr + base, '.', address.len - base) != NULL);
}

static void fuzz_other(core_str_t address, uint8_t service) {
    posting_picture_form_rule rule = {.formats = 1u, .service = service};
    uint8_t why = posting_picture_form_check(&rule, address);
    if (service == 2u) return;
    fuzz_must(!posting_picture_form_is_jpeg(address) || why == POSTING_PICTURE_FORM_OK);
    fuzz_must((why >= POSTING_PICTURE_FORM_NOT_LISTED) == (posting_picture_form_words(why).start != NULL));
    rule.converted = 1u;
    fuzz_must(posting_picture_form_check(&rule, address) == POSTING_PICTURE_FORM_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char base[] = "https://media.example.test/";
    static char room[512];
    size_t start = sizeof base - 1u;
    size_t len = size < 256u ? size : 256u;
    memcpy(room, base, start);
    if (len > 0) memcpy(room + start, data, len);
    fuzz_viber((core_str_t){room, len + start}, start);
    fuzz_other((core_str_t){room, len + start}, size > 0 ? (uint8_t)(data[0] % 8u) : 0u);
    (void)posting_picture_form_is_jpeg((core_str_t){room + start, len});
    return 0;
}
