#ifndef LIB_FMT_WORKNOTE_TESTS_WORKNOTE_KIT_H
#define LIB_FMT_WORKNOTE_TESTS_WORKNOTE_KIT_H

#include "lib/fmt/worknote/worknote.h"

enum { KIT_ROOM = 16384 };

typedef struct kit_text {
    char room[KIT_ROOM];
    core_buf_t buf;
} kit_text;

typedef struct kit_frame {
    const char *head;
    const char *piece;
    const char *tail;
} kit_frame;

__attribute__((warn_unused_result)) core_str_t worknote_kit_note(void);
__attribute__((warn_unused_result)) core_str_t worknote_kit_changed(kit_text *into, const char *old, const char *put);
__attribute__((warn_unused_result)) core_str_t worknote_kit_framed(kit_text *into, const kit_frame *frame, uint32_t times);
__attribute__((warn_unused_result)) bool worknote_kit_parse(core_str_t written, worknote *note);

#endif
