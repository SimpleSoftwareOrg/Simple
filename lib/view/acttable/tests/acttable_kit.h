#ifndef LIB_VIEW_ACTTABLE_TESTS_ACTTABLE_KIT_H
#define LIB_VIEW_ACTTABLE_TESTS_ACTTABLE_KIT_H

#include "lib/view/acttable/acttable.h"

typedef enum {
    ACTTABLE_KIT_WHOSE = 0,
    ACTTABLE_KIT_WHOSE_IN_TEAM,
    ACTTABLE_KIT_MEMBER,
    ACTTABLE_KIT_STRANGER,
    ACTTABLE_KIT_OWNER,
    ACTTABLE_KIT_AGENT,
    ACTTABLE_KIT_MACHINE,
    ACTTABLE_KIT_WHOSE_TOKEN,
    ACTTABLE_KIT_OWNER_TOKEN,
    ACTTABLE_KIT_ASKERS
} acttable_kit_asker;

typedef enum {
    ACTTABLE_KIT_TO_MORE_PEOPLE = 0,
    ACTTABLE_KIT_TO_EVERYBODY,
    ACTTABLE_KIT_SEND_BACK,
    ACTTABLE_KIT_PUBLIC_TEXT,
    ACTTABLE_KIT_LOOK,
    ACTTABLE_KIT_ASK_FOR_IT,
    ACTTABLE_KIT_STANDING_YES,
    ACTTABLE_KIT_NEW_PASSKEY,
    ACTTABLE_KIT_WITHOUT_GUARD,
    ACTTABLE_KIT_ROWS
} acttable_kit_place;

typedef struct acttable_kit_wanted {
    acttable_reason reasons[ACTTABLE_KIT_ASKERS];
} acttable_kit_wanted;

extern const acttable acttable_kit_table;
extern const acttable_kit_wanted acttable_kit_whose_or_owner;
extern const acttable_kit_wanted acttable_kit_whose_team_or_owner;
extern const acttable_kit_wanted acttable_kit_team;
extern const acttable_kit_wanted acttable_kit_owner;
extern const acttable_kit_wanted acttable_kit_whose;

__attribute__((warn_unused_result)) const acttable_row *acttable_kit_row(acttable_kit_place place);
__attribute__((warn_unused_result)) acttable_asker acttable_kit_who(acttable_kit_asker asker);
__attribute__((warn_unused_result)) acttable_facts acttable_kit_facts(acttable_kit_asker asker, acttable_reach reach);
__attribute__((warn_unused_result)) acttable_answer acttable_kit_may(const acttable_row *row, acttable_kit_asker asker, acttable_reach reach);
__attribute__((warn_unused_result)) acttable_answer acttable_kit_question(const acttable_rule *rule, acttable_kit_asker asker, acttable_reach reach);
__attribute__((warn_unused_result)) bool acttable_kit_is(acttable_answer answer, acttable_reason reason, uint32_t act);

#endif
