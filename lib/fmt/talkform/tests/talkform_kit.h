#ifndef LIB_FMT_TALKFORM_TESTS_TALKFORM_KIT_H
#define LIB_FMT_TALKFORM_TESTS_TALKFORM_KIT_H

#include "lib/fmt/talkform/talkform.h"

enum { TALKFORM_KIT_ROOM = TALKFORM_BYTES + 64 };

typedef struct talkform_kit_text {
    char room[TALKFORM_KIT_ROOM];
    core_buf_t buf;
} talkform_kit_text;

typedef struct talkform_kit_change {
    talkform_kind kind;
    const char *old;
    const char *fresh;
    const char *tail;
} talkform_kit_change;

extern const char *const talkform_kit_examples[TALKFORM_KINDS];

__attribute__((warn_unused_result)) core_str_t talkform_kit_changed(talkform_kit_text *into, talkform_kit_change change);
__attribute__((warn_unused_result)) bool talkform_kit_is_empty(const talkform *form);

#endif
