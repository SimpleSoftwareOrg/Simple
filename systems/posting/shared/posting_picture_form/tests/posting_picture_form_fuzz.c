#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char base[] = "https://media.example.test/";
    static char room[512];
    posting_picture_form_rule rule = {.formats = 1u, .service = 2u};
    size_t len = size < 256u ? size : 256u;
    uint8_t why;
    memcpy(room, base, sizeof base - 1u);
    if (len > 0) memcpy(room + sizeof base - 1u, data, len);
    len += sizeof base - 1u;
    why = posting_picture_form_check(&rule, (core_str_t){room, len});
    if (why == POSTING_PICTURE_FORM_SETTING) __builtin_trap();
    if ((why == POSTING_PICTURE_FORM_OK) != posting_picture_form_is_jpeg((core_str_t){room, len})) __builtin_trap();
    if (why == POSTING_PICTURE_FORM_OK && memchr(room + sizeof base - 1u, '.', len - (sizeof base - 1u)) == NULL) __builtin_trap();
    (void)posting_picture_form_is_jpeg((core_str_t){room + sizeof base - 1u, len - (sizeof base - 1u)});
    return 0;
}
