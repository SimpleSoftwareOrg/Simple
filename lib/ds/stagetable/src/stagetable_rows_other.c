#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

static const stagetable_row incident_rows[] = {
    {
        .stage = STAGETABLE_INVESTIGATE, .name = "look", .worker = STAGETABLE_AGENT, .doer = "investigator",
        .gets = STAGETABLE_WORDS, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_NAME_THE_KIND, STAGETABLE_AGAIN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_GUARD},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_NAME_THE_KIND, .name = "name the kind", .worker = STAGETABLE_AGENT,
        .doer = "investigator", .gets = STAGETABLE_FINDINGS, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_INVESTIGATE, STAGETABLE_GOES_UP, STAGETABLE_ASKS,
                   STAGETABLE_AGAIN, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP,
                   STAGETABLE_REPAIR_WITH_GUARD},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_REPAIR_WITH_GUARD, .name = "repair with its guard", .worker = STAGETABLE_AGENT,
        .doer = "coder", .gets = STAGETABLE_FINDINGS, .gives = STAGETABLE_RESULT,
        .follow = {STAGETABLE_READERS, STAGETABLE_INVESTIGATE, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_GUARD},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS, .name = "readers", .worker = STAGETABLE_AGENT, .doer = "reader",
        .gets = STAGETABLE_RESULT, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_LANDED, STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_GOES_UP, STAGETABLE_ASKS,
                   STAGETABLE_AGAIN, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_REPAIR_WITH_GUARD,
                   STAGETABLE_LANDED},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_LANDED, .name = "landed", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "landing",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_GUARD, STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_REPAIR_WITH_GUARD,
                   STAGETABLE_GUARD},
        .undone = STAGETABLE_REPAIR_WITH_GUARD,
    },
    {
        .stage = STAGETABLE_GUARD, .name = "guard", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "faults",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_REPAIR_WITH_GUARD, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_ASKS,
                   STAGETABLE_CLOSED},
        .undone = STAGETABLE_REPAIR_WITH_GUARD,
    },
};

const stagetable stagetable_incident = {
    .own = {incident_rows, sizeof incident_rows / sizeof incident_rows[0]},
    .work = STAGETABLE_REPAIR_WITH_GUARD,
};

static const stagetable_row investigation_rows[] = {
    {
        .stage = STAGETABLE_INVESTIGATE, .name = "investigate", .worker = STAGETABLE_AGENT, .doer = "investigator",
        .gets = STAGETABLE_WORDS, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_READERS, STAGETABLE_AGAIN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_READERS},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS, .name = "readers", .worker = STAGETABLE_AGENT, .doer = "reader",
        .gets = STAGETABLE_FINDINGS, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_INVESTIGATE, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_INVESTIGATE, STAGETABLE_CLOSED},
        .undone = STAGETABLE_STAYS,
    },
};

const stagetable stagetable_investigation = {
    .own = {investigation_rows, sizeof investigation_rows / sizeof investigation_rows[0]},
    .work = STAGETABLE_INVESTIGATE,
};

static const stagetable_row goal_rows[] = {
    {
        .stage = STAGETABLE_ANALYSIS, .name = "analysis", .worker = STAGETABLE_AGENT, .doer = "analyst",
        .gets = STAGETABLE_WORDS, .gives = STAGETABLE_ANALYSED,
        .follow = {STAGETABLE_EXAMPLES, STAGETABLE_AGAIN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_EXAMPLES},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_EXAMPLES, .name = "examples", .worker = STAGETABLE_PERSON, .doer = "confirm examples",
        .gets = STAGETABLE_ANALYSED, .asker = STAGETABLE_ITEMS_ASK, .silence_minutes = STAGETABLE_DAY_MINUTES,
        .follow = {STAGETABLE_CHILDREN, STAGETABLE_ANALYSIS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ANALYSIS, STAGETABLE_CHILDREN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_CHILDREN, .name = "children", .worker = STAGETABLE_ALL_CHILDREN, .doer = "children",
        .gets = STAGETABLE_ANALYSED,
        .follow = {STAGETABLE_APPROVAL, STAGETABLE_ANALYSIS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ANALYSIS,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_ANALYSIS, STAGETABLE_APPROVAL},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_APPROVAL, .name = "approval", .worker = STAGETABLE_PERSON, .doer = "approve",
        .gets = STAGETABLE_ANALYSED, .asker = STAGETABLE_ITEMS_ASK,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_ANALYSIS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS},
        .undone = STAGETABLE_CHILDREN,
    },
};

const stagetable stagetable_goal = {
    .own = {goal_rows, sizeof goal_rows / sizeof goal_rows[0]},
    .work = STAGETABLE_ANALYSIS,
};

static const stagetable_row held_test_rows[] = {
    {
        .stage = STAGETABLE_INVESTIGATE, .name = "look", .worker = STAGETABLE_AGENT, .doer = "investigator",
        .gets = STAGETABLE_WORDS, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_REPAIR, STAGETABLE_AGAIN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_READERS},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_REPAIR, .name = "repair", .worker = STAGETABLE_AGENT, .doer = "coder",
        .gets = STAGETABLE_FINDINGS, .gives = STAGETABLE_RESULT,
        .follow = {STAGETABLE_RULE_CHECK, STAGETABLE_INVESTIGATE, STAGETABLE_GOES_UP, STAGETABLE_ASKS,
                   STAGETABLE_AGAIN, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_RULE_CHECK},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_RULE_CHECK, .name = "rule check", .worker = STAGETABLE_PROGRAM, .doer = "rules",
        .gets = STAGETABLE_RESULT, .gives = STAGETABLE_REPORT,
        .follow = {STAGETABLE_READERS, STAGETABLE_REPAIR, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_REPAIR,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_REPAIR, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS, .name = "readers", .worker = STAGETABLE_AGENT, .doer = "reader",
        .gets = STAGETABLE_RESULT, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_LANDED, STAGETABLE_REPAIR, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_REPAIR, STAGETABLE_LANDED},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_LANDED, .name = "landed", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "landing",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_REPAIR, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_REPAIR,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_REPAIR, STAGETABLE_CLOSED},
        .undone = STAGETABLE_REPAIR,
    },
};

const stagetable stagetable_held_test = {
    .own = {held_test_rows, sizeof held_test_rows / sizeof held_test_rows[0]},
    .work = STAGETABLE_REPAIR,
};
