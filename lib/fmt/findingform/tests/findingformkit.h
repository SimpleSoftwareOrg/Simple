#ifndef LIB_FMT_FINDINGFORM_TESTS_FINDINGFORMKIT_H
#define LIB_FMT_FINDINGFORM_TESTS_FINDINGFORMKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/findingform/findingform.h"

enum {
    FINDINGFORMKIT_ROOM = FINDINGFORM_BYTES + 4096,
    FINDINGFORMKIT_SHORT_ROOM = FINDINGFORM_SHORT_BYTES + 128,
    FINDINGFORMKIT_BASE_FIRST = 0x4b,
    FINDINGFORMKIT_PATCH_FIRST = 0x3f
};

#define FINDINGFORMKIT_BASE_HEX "4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d"
#define FINDINGFORMKIT_PATCH_HEX "3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c"

typedef struct findingformkit_text {
    core_buf_t into;
    char bytes[FINDINGFORMKIT_ROOM];
} findingformkit_text;

void findingformkit_pair(uint8_t *bytes, size_t count, uint32_t first, uint32_t second);
void findingformkit_change(findingform_change *change);
void findingformkit_sample(findingform *form);
__attribute__((warn_unused_result)) core_str_t findingformkit_write(findingformkit_text *text, const findingform *form);
__attribute__((warn_unused_result)) core_str_t findingformkit_with(findingformkit_text *text, core_str_t written, const char *old, const char *fresh);
__attribute__((warn_unused_result)) bool findingformkit_refused(core_str_t text, findingform_reason reason, uint32_t line);
__attribute__((warn_unused_result)) findingform_answer findingformkit_judge(const findingform *form);

#endif
