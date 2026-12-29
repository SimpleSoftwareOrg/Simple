#ifndef LIB_VIEW_FINDLIST_TESTS_FINDLIST_KIT_H
#define LIB_VIEW_FINDLIST_TESTS_FINDLIST_KIT_H

#include "lib/view/findlist/findlist.h"

enum {
    FINDLIST_KIT_WORKER = 1,
    FINDLIST_KIT_LEAD = 2,
    FINDLIST_KIT_ACTIONS = 13,
    FINDLIST_KIT_SCREENS = 5,
    FINDLIST_KIT_PANELS = 6,
    FINDLIST_KIT_FOUND = 2,
    FINDLIST_KIT_TEXT = 512
};

typedef struct findlist_kit_person {
    uint32_t rights;
    uint32_t later;
    const char *reason;
} findlist_kit_person;

extern const findlist_kit_person findlist_kit_lead;
extern const findlist_kit_person findlist_kit_worker;
extern findlist_room findlist_kit_room;
extern findlist_rows findlist_kit_rows;

__attribute__((warn_unused_result)) findlist_answer findlist_kit_may(const void *person, const findlist_action *action);
__attribute__((warn_unused_result)) findlist_lists findlist_kit_lists(const findlist_kit_person *person);
__attribute__((warn_unused_result)) findlist_lists findlist_kit_actions(const findlist_action *actions, size_t count);
__attribute__((warn_unused_result)) findlist_places findlist_kit_hits(void);
__attribute__((warn_unused_result)) bool findlist_kit_find(const findlist_lists *lists, const char *typed);
__attribute__((warn_unused_result)) const char *findlist_kit_titles(uint32_t most);
__attribute__((warn_unused_result)) const char *findlist_kit_key(uint32_t index);
__attribute__((warn_unused_result)) findlist_choice findlist_kit_choose(const findlist_lists *lists, const char *key);
__attribute__((warn_unused_result)) bool findlist_kit_is(core_str_t text, const char *wanted);
__attribute__((warn_unused_result)) core_str_t findlist_kit_text(const char *text);

#endif
