#ifndef LIB_VIEW_NEWMARK_TESTS_NEWMARK_KIT_H
#define LIB_VIEW_NEWMARK_TESTS_NEWMARK_KIT_H

#include "lib/view/newmark/newmark.h"

enum { NEWMARK_KIT_ASH = 7, NEWMARK_KIT_QUESTION = 77, NEWMARK_KIT_CHANGES = 6, NEWMARK_KIT_START = 1000000, NEWMARK_KIT_TYPED = 64 };

typedef struct newmark_kit {
    newmark_change changes[NEWMARK_KIT_CHANGES];
    core_str_t drawn[NEWMARK_PLACES_MAX];
    newmark_marks marks;
    newmark_view view;
    newmark_asked asked;
    newmark_record record;
    screenasks_book book;
    answerbar_bar bar;
    answerbar_given given;
    uint32_t seed;
    uint8_t reserved[4];
    char typed_path[NEWMARK_KIT_TYPED];
    char typed[NEWMARK_KIT_TYPED];
} newmark_kit;

__attribute__((warn_unused_result)) newmark_kit *newmark_kit_start(void);
void newmark_kit_add(newmark_kit *kit, uint64_t question, const char *says, const char *place);
__attribute__((warn_unused_result)) const char *newmark_kit_page(const newmark_kit *kit);
__attribute__((warn_unused_result)) const a2ui_view_surface_t *newmark_kit_surface(const newmark_kit *kit);
__attribute__((warn_unused_result)) const char *newmark_kit_data(const newmark_kit *kit, const char *path);
__attribute__((warn_unused_result)) bool newmark_kit_says(const newmark_kit *kit, const char *words);
__attribute__((warn_unused_result)) newmark_told newmark_kit_press(newmark_kit *kit, const char *name, const char *context);
__attribute__((warn_unused_result)) newmark_told newmark_kit_open(newmark_kit *kit);
__attribute__((warn_unused_result)) newmark_told newmark_kit_keep(newmark_kit *kit, const char *text);
__attribute__((warn_unused_result)) bool newmark_kit_show(newmark_kit *kit, uint64_t after);
__attribute__((warn_unused_result)) answerbar_told newmark_kit_bar(newmark_kit *kit, uint32_t slot, bool gives, uint64_t after);
__attribute__((warn_unused_result)) newmark_told newmark_kit_answer(newmark_kit *kit);
__attribute__((warn_unused_result)) bool newmark_kit_no_record(const newmark_kit *kit);
__attribute__((warn_unused_result)) bool newmark_kit_sees(const newmark_kit *kit, const char *words);
__attribute__((warn_unused_result)) newmark_told newmark_kit_tap(newmark_kit *kit, const char *words);
__attribute__((warn_unused_result)) const char *newmark_kit_link(const newmark_kit *kit, const char *words);
__attribute__((warn_unused_result)) bool newmark_kit_type(newmark_kit *kit, const char *label, const char *text);

#endif
