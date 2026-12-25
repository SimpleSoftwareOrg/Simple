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

mockuppage_kit *mockuppage_kit_new(void);
mockuppage_kit *mockuppage_kit_now(void);
void mockuppage_kit_file(const char *name, const char *text);
void mockuppage_kit_page(const char *name, uint32_t texts);
bool mockuppage_kit_begin(void);
bool mockuppage_kit_round(uint32_t variants);
bool mockuppage_kit_many(const uint32_t *texts, uint32_t variants);
void mockuppage_kit_ask(uint32_t seed);
bool mockuppage_kit_answer(uint32_t slot, uint64_t after, bool gives);

mockuppage_told mockuppage_kit_look(const char *view);
mockuppage_told mockuppage_kit_tap(const char *part);
mockuppage_told mockuppage_kit_place(const char *part, uint32_t across, uint32_t down);
mockuppage_told mockuppage_kit_keep(const char *text);
mockuppage_told mockuppage_kit_take(mockuppage_pressed kind, uint32_t number);

a2ui_view_rc_t mockuppage_kit_show(void);
const char *mockuppage_kit_sent(void);
size_t mockuppage_kit_parts(void);
const char *mockuppage_kit_kind(const char *label);
const char *mockuppage_kit_prop(const char *label, const char *key);
const char *mockuppage_kit_data(const char *path);
bool mockuppage_kit_can_be_sent_anew(void);

#endif
