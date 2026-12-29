#ifndef LIB_VIEW_MOCKUPPAGE_TESTS_MOCKUPPAGE_KIT_H
#define LIB_VIEW_MOCKUPPAGE_TESTS_MOCKUPPAGE_KIT_H

#include "lib/view/mockuppage/mockuppage.h"

enum { MOCKUPPAGE_KIT_BYTES = 262144, MOCKUPPAGE_KIT_WINDOW = 1280, MOCKUPPAGE_KIT_START = 1000000 };

typedef struct mockuppage_kit {
    mockup_file rows[MOCKUP_FILES_MAX];
    mockup_files files;
    mockup_set set;
    mockuppage_eyes eyes;
    mockuppage_opening opening;
    mockuppage_state state;
    screenasks_book book;
    answerbar_bar bar;
    answerbar_decision decision;
    answerbar_given given;
    uint64_t after;
} mockuppage_kit;

__attribute__((warn_unused_result)) mockuppage_kit *mockuppage_kit_new(void);
__attribute__((warn_unused_result)) mockuppage_kit *mockuppage_kit_now(void);
void mockuppage_kit_file(const char *name, const char *text);
void mockuppage_kit_page(const char *name, uint32_t texts);
__attribute__((warn_unused_result)) bool mockuppage_kit_begin(void);
__attribute__((warn_unused_result)) bool mockuppage_kit_round(uint32_t variants);
__attribute__((warn_unused_result)) bool mockuppage_kit_many(const uint32_t *texts, uint32_t variants);
void mockuppage_kit_ask(uint32_t seed);
__attribute__((warn_unused_result)) bool mockuppage_kit_answer(uint32_t slot, uint64_t after, bool gives);

__attribute__((warn_unused_result)) mockuppage_told mockuppage_kit_look(const char *view);
__attribute__((warn_unused_result)) mockuppage_told mockuppage_kit_tap(const char *part);
__attribute__((warn_unused_result)) mockuppage_told mockuppage_kit_place(const char *part, uint32_t across, uint32_t down);
__attribute__((warn_unused_result)) mockuppage_told mockuppage_kit_keep(const char *text);
__attribute__((warn_unused_result)) mockuppage_told mockuppage_kit_take(mockuppage_pressed kind, uint32_t number);

__attribute__((warn_unused_result)) a2ui_view_rc_t mockuppage_kit_show(void);
__attribute__((warn_unused_result)) const char *mockuppage_kit_sent(void);
__attribute__((warn_unused_result)) size_t mockuppage_kit_parts(void);
__attribute__((warn_unused_result)) const char *mockuppage_kit_kind(const char *label);
__attribute__((warn_unused_result)) const char *mockuppage_kit_prop(const char *label, const char *key);
__attribute__((warn_unused_result)) const char *mockuppage_kit_data(const char *path);
__attribute__((warn_unused_result)) bool mockuppage_kit_can_be_sent_anew(void);

#endif
