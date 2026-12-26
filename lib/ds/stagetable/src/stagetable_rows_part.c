#include "lib/ds/stagetable/src/stagetable_internal.h"
#include "lib/ds/stagetable/stagetable.h"

static const stagetable_row part_rows[] = {
    {
        .stage = STAGETABLE_DESIGN, .name = "design", .worker = STAGETABLE_AGENT, .doer = "designer",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_DESIGNED,
        .follow = {STAGETABLE_DESIGN_CHECK, STAGETABLE_GOES_UP, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_DESIGN_CHECK},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_DESIGN_CHECK, .name = "design check", .worker = STAGETABLE_PROGRAM, .doer = "design",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_LIST_OF_PARTS,
        .follow = {STAGETABLE_EMPTY_MODULES, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS,
                   STAGETABLE_DESIGN, STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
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
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_BUILD},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_CHILDREN, .name = "children", .worker = STAGETABLE_ALL_CHILDREN, .doer = "children",
        .gets = STAGETABLE_LIST_OF_PARTS,
        .follow = {STAGETABLE_BUILD, STAGETABLE_DESIGN, STAGETABLE_DESIGN, STAGETABLE_ASKS, STAGETABLE_DESIGN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_DESIGN, STAGETABLE_BUILD},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_BUILD, .name = "build", .worker = STAGETABLE_AGENT, .doer = "coder",
        .gets = STAGETABLE_DESIGNED, .gives = STAGETABLE_RESULT,
        .follow = {STAGETABLE_RULE_CHECK, STAGETABLE_DESIGN, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_GOES_UP, STAGETABLE_RULE_CHECK},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_RULE_CHECK, .name = "rule check", .worker = STAGETABLE_PROGRAM, .doer = "rules",
        .gets = STAGETABLE_RESULT, .gives = STAGETABLE_REPORT,
        .follow = {STAGETABLE_READERS, STAGETABLE_BUILD, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_BUILD,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_BUILD, STAGETABLE_AGAIN},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_READERS, .name = "readers", .worker = STAGETABLE_AGENT, .doer = "reader",
        .gets = STAGETABLE_RESULT, .gives = STAGETABLE_FINDINGS,
        .follow = {STAGETABLE_LANDED, STAGETABLE_BUILD, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_AGAIN,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_BUILD, STAGETABLE_LANDED},
        .undone = STAGETABLE_STAYS,
    },
    {
        .stage = STAGETABLE_LANDED, .name = "landed", .worker = STAGETABLE_OTHER_SYSTEM, .doer = "landing",
        .gets = STAGETABLE_RESULT,
        .follow = {STAGETABLE_CLOSED, STAGETABLE_BUILD, STAGETABLE_GOES_UP, STAGETABLE_ASKS, STAGETABLE_BUILD,
                   STAGETABLE_AGAIN, STAGETABLE_RESTS, STAGETABLE_BUILD, STAGETABLE_CLOSED},
        .undone = STAGETABLE_BUILD,
    },
};

const stagetable stagetable_part = {
    .own = {part_rows, sizeof part_rows / sizeof part_rows[0]},
    .work = STAGETABLE_BUILD,
};
