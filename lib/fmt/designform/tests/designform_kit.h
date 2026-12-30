#ifndef LIB_FMT_DESIGNFORM_TESTS_DESIGNFORM_KIT_H
#define LIB_FMT_DESIGNFORM_TESTS_DESIGNFORM_KIT_H

#include "lib/fmt/designform/designform.h"

enum { KIT_ROOM = DESIGNFORM_BYTES + 2 };

typedef struct kit_text {
    char room[KIT_ROOM];
    core_buf_t buf;
} kit_text;

__attribute__((warn_unused_result)) core_str_t kit_example(designform_kind kind);
__attribute__((warn_unused_result)) core_str_t designform_folders_example(void);
__attribute__((warn_unused_result)) core_str_t kit_changed(kit_text *into, designform_kind kind, const char *old, const char *new);
void designform_start(kit_text *into, designform_kind kind);
void designform_repeat(kit_text *into, const char *pattern, uint32_t count);

#endif
