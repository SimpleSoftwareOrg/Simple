#ifndef LIB_VIEW_PAGELOOK_TESTS_PAGELOOK_KIT_H
#define LIB_VIEW_PAGELOOK_TESTS_PAGELOOK_KIT_H

#include "lib/view/pagelook/pagelook.h"

enum { KIT_NEXT = 0, KIT_NIGHTS, KIT_READS, KIT_LINES_BYTES = 65536, KIT_LONG_NAME = 64 };

typedef struct look_kit_read {
    const char *title;
    const char *hidden;
    uint32_t count;
    uint32_t rest;
    uint32_t asked;
    uint32_t calls;
    int64_t brand;
    core_str_t after;
    pagelook_state state;
    uint32_t helpers;
    uint32_t before;
    bool gone;
    bool torn;
    bool odd;
    uint8_t reserved[1];
} look_kit_read;

typedef struct look_kit {
    pagelook_page page;
    pagelook_ask ask;
    pagelook_asks asks;
    look_kit_read reads[KIT_READS];
    core_buf_t lines;
    uint32_t steps;
    uint32_t most_calls;
} look_kit;

extern const pagelook_words look_kit_words[KIT_READS];
extern const char look_kit_mark[];

__attribute__((warn_unused_result)) look_kit *pagelook_look_kit_begin(void);
__attribute__((warn_unused_result)) pagelook *look_kit_look(size_t capacity);
__attribute__((warn_unused_result)) bool look_kit_clean(size_t capacity);
__attribute__((warn_unused_result)) pagelook_turn look_kit_run(look_kit *kit, size_t capacity);
__attribute__((warn_unused_result)) const char *pagelook_look_kit_lines(void);
__attribute__((warn_unused_result)) bool look_kit_says(const char *words);
__attribute__((warn_unused_result)) uint32_t look_kit_count(const char *words);
__attribute__((warn_unused_result)) bool look_kit_leaks(void);
__attribute__((warn_unused_result)) const char *look_kit_edited(const char *document, const char *old, const char *fresh);
__attribute__((warn_unused_result)) const char *look_kit_document(const char *old, const char *fresh);

#endif
