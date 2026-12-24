#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

static const stagetable_row full_rows[] = {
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
        .follow = {STAGETABLE_SYSTEMS, STAGETABLE_ANALYSIS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ANALYSIS, STAGETABLE_SYSTEMS},
        .undone = STAGETABLE_STAYS,
        .beside = {STAGETABLE_SYSTEMS, STAGETABLE_DESIGN, STAGETABLE_DESIGN_CHECK, STAGETABLE_DRAW,
                   STAGETABLE_DRAWING_CHECK, STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_EMPTY_MODULES,
                   STAGETABLE_CRITICS},
    },
    {
        .stage = STAGETABLE_SYSTEMS, .name = "systems", .worker = STAGETABLE_AGENT, .doer = "designer",
        .gets = STAGETABLE_ANALYSED, .gives = STAGETABLE_DESIGNED,
        .follow = {STAGETABLE_DESIGN, STAGETABLE_ANALYSIS, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_DESIGN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_DESIGN, .name = "designs", .worker = STAGETABLE_AGENT, .doer = "designer",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_DESIGNED,
        .follow = {STAGETABLE_DESIGN_CHECK, STAGETABLE_SYSTEMS, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_DESIGN_CHECK},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_DESIGN_CHECK, .name = "design check", .worker = STAGETABLE_PROGRAM, .doer = "design",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_LIST_OF_PARTS,
        .follow = {STAGETABLE_DRAW, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_DESIGN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_DRAW, .name = "drawings", .worker = STAGETABLE_AGENT, .doer = "designer",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_MOCKUP,
        .follow = {STAGETABLE_DRAWING_CHECK, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_EMPTY_MODULES},
        .undone = STAGETABLE_STAYS,
        .beside = {STAGETABLE_EMPTY_MODULES, STAGETABLE_CRITICS},
        .beside_without_screen = {STAGETABLE_SPLIT, STAGETABLE_CHILDREN},
    },
    {
        .stage = STAGETABLE_DRAWING_CHECK, .name = "drawing check", .worker = STAGETABLE_PROGRAM, .doer = "drawing",
        .gets = STAGETABLE_MOCKUP, .gives = STAGETABLE_PICTURES,
        .follow = {STAGETABLE_LOOK_AT_DRAWINGS, STAGETABLE_DRAW, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_DRAW,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DRAW, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
        .beside = {STAGETABLE_EMPTY_MODULES, STAGETABLE_CRITICS},
        .beside_without_screen = {STAGETABLE_SPLIT, STAGETABLE_CHILDREN},
    },
    {
        .stage = STAGETABLE_LOOK_AT_DRAWINGS, .name = "look at the drawings", .worker = STAGETABLE_PERSON,
        .doer = "look at mockups", .gets = STAGETABLE_PICTURES, .asker = STAGETABLE_ITEMS_ASK,
        .silence_minutes = STAGETABLE_DAY_MINUTES,
        .follow = {STAGETABLE_EMPTY_MODULES, STAGETABLE_DRAW, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_DRAW, STAGETABLE_EMPTY_MODULES},
        .undone = STAGETABLE_STAYS,
        .beside = {STAGETABLE_EMPTY_MODULES, STAGETABLE_CRITICS},
        .beside_without_screen = {STAGETABLE_SPLIT, STAGETABLE_CHILDREN},
    },
    {
        .stage = STAGETABLE_EMPTY_MODULES, .name = "empty modules", .worker = STAGETABLE_PROGRAM, .doer = "empty",
        .gets = STAGETABLE_LIST_OF_PARTS, .gives = STAGETABLE_REPORT,
        .follow = {STAGETABLE_CRITICS, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_DESIGN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_CRITICS, .name = "critics", .worker = STAGETABLE_AGENT, .doer = "critic",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_SPLIT, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_SPLIT},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_SPLIT, .name = "split", .worker = STAGETABLE_OWN_STEP, .doer = "split",
        .gets = STAGETABLE_LIST_OF_PARTS,
        .follow = {STAGETABLE_CHILDREN, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_CHILDREN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_CHILDREN, .name = "children", .worker = STAGETABLE_ALL_CHILDREN, .doer = "children",
        .gets = STAGETABLE_LIST_OF_PARTS,
        .follow = {STAGETABLE_READERS, STAGETABLE_DESIGN, STAGETABLE_DESIGN, STAGETABLE_ASKS, STAGETABLE_DESIGN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_READERS},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS, .name = "readers", .worker = STAGETABLE_AGENT, .doer = "reader",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_LANDED, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_LANDED},
        .undone = STAGETABLE_CHILDREN,
    },
};

static const stagetable_row small_rows[] = {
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
        .follow = {STAGETABLE_REPAIR, STAGETABLE_ANALYSIS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ANALYSIS, STAGETABLE_REPAIR},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_REPAIR, .name = "repair", .worker = STAGETABLE_AGENT, .doer = "coder",
        .gets = STAGETABLE_ANALYSED, .gives = STAGETABLE_RESULT,
        .follow = {STAGETABLE_RULE_CHECK, STAGETABLE_ANALYSIS, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_RULE_CHECK},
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
};

static const stagetable_row last_rows[] = {
    {
        .stage = STAGETABLE_LANDED, .name = "landed", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "landing",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_LIVE_FOR_ONE, STAGETABLE_THE_WORK, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_THE_WORK, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_THE_WORK,
                   STAGETABLE_LIVE_FOR_ONE},
        .undone = STAGETABLE_THE_WORK,
    },
    {
        .stage = STAGETABLE_LIVE_FOR_ONE, .name = "live for one", .worker = STAGETABLE_OTHER_SYSTEM,
        .doer = "release", .gets = STAGETABLE_ANALYSED,
        .follow = {STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_THE_WORK, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_THE_WORK, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_THE_WORK, STAGETABLE_APPROVAL},
        .undone = STAGETABLE_THE_WORK,
    },
    {
        .stage = STAGETABLE_EXAMPLE_RESULTS, .name = "example results", .worker = STAGETABLE_PROGRAM,
        .doer = "examples", .gets = STAGETABLE_RESULT, .gives = STAGETABLE_REPORT,
        .follow = {STAGETABLE_APPROVAL, STAGETABLE_OFF_AGAIN, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_OFF_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_OFF_AGAIN, STAGETABLE_APPROVAL},
        .undone = STAGETABLE_THE_WORK,
    },
    {
        .stage = STAGETABLE_APPROVAL, .name = "approval", .worker = STAGETABLE_PERSON, .doer = "live only for you",
        .gets = STAGETABLE_REPORT, .asker = STAGETABLE_RELEASE_ASKS_WHEN_IT_RUNS,
        .follow = {STAGETABLE_TO_MORE_PEOPLE, STAGETABLE_OFF_AGAIN, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS,
                   STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_ASKS},
        .undone = STAGETABLE_THE_WORK,
    },
    {
        .stage = STAGETABLE_OFF_AGAIN, .name = "off again", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "release",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_THE_WORK, STAGETABLE_AGAIN, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_ASKS, STAGETABLE_THE_WORK},
        .undone = STAGETABLE_THE_WORK,
    },
    {
        .stage = STAGETABLE_TO_MORE_PEOPLE, .name = "to more people", .worker = STAGETABLE_OTHER_SYSTEM,
        .doer = "release", .gets = STAGETABLE_ANALYSED,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_OFF_AGAIN, STAGETABLE_ASKS, STAGETABLE_ASKS, STAGETABLE_OFF_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_OFF_AGAIN, STAGETABLE_CLOSED},
        .undone = STAGETABLE_THE_WORK,
    },
};

const stagetable stagetable_full = {
    .own = {full_rows, sizeof full_rows / sizeof full_rows[0]},
    .last = {last_rows, sizeof last_rows / sizeof last_rows[0]},
    .work = STAGETABLE_DESIGN,
};

const stagetable stagetable_small = {
    .own = {small_rows, sizeof small_rows / sizeof small_rows[0]},
    .last = {last_rows, sizeof last_rows / sizeof last_rows[0]},
    .work = STAGETABLE_REPAIR,
    .grows = {STAGETABLE_FULL, STAGETABLE_SYSTEMS},
};
