#include "lib/view/sight/tests/sight_kit.h"

static const uint32_t g_people[] = {5, SIGHT_KIT_ME};

const char *const sight_kit_wanted[SIGHT_ROWS][SIGHT_ASKERS] = {
    {"wwwwwww", "nwwnnnn", "nnnwnnn"}, {"wwwwwww", "nnnnnwn", "wwwwwww"}, {"swsssss", "nwnnnnn", "nnnnnnn"},
    {"wwwwwww", "nnnnnnn", "sssssss"}, {"wwwwwww", "nwnnnnn", "nnnnnnn"}, {"wwwwwww", "nnnnnnn", "nnnwnnn"},
    {"ssssssw", "nnnnnnn", "sssssss"}, {"wwwwwww", "nwnnnnn", "nnnnnnn"}, {"wwwwwww", "nnnnwnn", "nnnnwnn"},
    {"wwwwwww", "nnnnnnn", "nnnnnnn"},
};

sight_thing sight_kit_thing(sight_kind kind, uint32_t fact) {
    return (sight_thing){
        .shared_with = g_people,
        .shared_count = fact == SIGHT_KIT_SHARED ? 2 : 1,
        .whose = fact == SIGHT_KIT_OWN ? SIGHT_KIT_ME : SIGHT_KIT_OTHER,
        .kind = kind,
        .of_task = fact == SIGHT_KIT_OF_TASK,
        .of_project = fact == SIGHT_KIT_OF_PROJECT,
        .may_use = fact == SIGHT_KIT_MAY_USE,
        .with_reason = fact == SIGHT_KIT_WITH_REASON,
    };
}

sight_thing sight_kit_all(sight_kind kind) {
    return (sight_thing){
        .shared_with = g_people,
        .shared_count = 2,
        .whose = SIGHT_KIT_ME,
        .kind = kind,
        .of_task = true,
        .of_project = true,
        .may_use = true,
        .with_reason = true,
    };
}

sight_answer sight_kit_answer(char sign) {
    if (sign == 'w') return SIGHT_WHOLE;
    return sign == 's' ? SIGHT_WITHOUT_CONTENT : SIGHT_NOT_AT_ALL;
}
