#ifndef LIB_VIEW_SCREENQUESTION_TESTS_SCREENQUESTION_KIT_H
#define LIB_VIEW_SCREENQUESTION_TESTS_SCREENQUESTION_KIT_H

#include "lib/view/screenframe/tests/screenframe_page_kit.h"
#include "lib/view/screenquestion/screenquestion.h"

enum {
    ASK_LIST = 12,
    ASK_LONG = 8192,
    ASK_PLACES = (int)SCREENQUESTION_DEED_COUNT * (int)SCREENQUESTION_ITEMS,
    ASK_FACT_PLACES = (int)SCREENQUESTION_DEED_COUNT * (int)SCREENQUESTION_FACTS_MAX
};

typedef struct ask_kit {
    screenquestion asks;
    screenquestion_asked asked;
    core_str_t warnings[ASK_LIST];
    core_str_t pictures[ASK_LIST];
    page_kit read;
} ask_kit;

extern const char ask_number[];
extern const char ask_hash[];
extern const char ask_picture[];
extern const char *const ask_facts[SCREENQUESTION_FACTS_MAX];
extern char ask_lines[SCREENFRAME_LINES_MAX];

core_str_t ask_str(const char *words);
screenquestion_fact ask_there(const char *words);
ask_kit *ask_begin(void);
ask_kit *ask_begin_long(void);
ask_kit *ask_for(uint8_t deed);
void ask_set(ask_kit *kit, uint32_t item, const char *words);
void ask_leave_out(ask_kit *kit, uint32_t item);
bool ask_needs_item(uint8_t deed, uint32_t item);
bool ask_write(ask_kit *kit);
bool ask_says(const char *words);
bool ask_has_yes(void);
bool ask_refuses(ask_kit *kit, uint32_t why, const char *said);
bool ask_silent(ask_kit *kit);
size_t ask_place(const char *list, const char *name);

#endif
