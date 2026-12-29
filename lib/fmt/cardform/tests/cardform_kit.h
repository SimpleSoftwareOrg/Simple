#ifndef LIB_FMT_CARDFORM_TESTS_CARDFORM_KIT_H
#define LIB_FMT_CARDFORM_TESTS_CARDFORM_KIT_H

#include "lib/fmt/cardform/cardform.h"

enum { CARDFORM_KIT_ROOM = CARDFORM_BYTES + 2 };

typedef struct cardform_kit_text {
    char room[CARDFORM_KIT_ROOM];
    core_buf_t buf;
} cardform_kit_text;

__attribute__((warn_unused_result)) core_str_t cardform_kit_example(void);
__attribute__((warn_unused_result)) core_str_t cardform_kit_changed(cardform_kit_text *into, const char *old, const char *new);
__attribute__((warn_unused_result)) core_str_t cardform_kit_behind(cardform_kit_text *into, const char *cards);
__attribute__((warn_unused_result)) core_str_t cardform_kit_repeat(cardform_kit_text *into, const char *pattern, uint32_t count);
__attribute__((warn_unused_result)) core_str_t cardform_kit_full(cardform_kit_text *into, uint32_t last);

#endif
