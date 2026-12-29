#ifndef LIB_DS_DESIGNPATH_DESIGNPATH_H
#define LIB_DS_DESIGNPATH_DESIGNPATH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/designfit/designfit.h"

enum {
    DESIGNPATH_STEPS = 1024,
    DESIGNPATH_NAMED = 64,
    DESIGNPATH_EVENTS = 16,
    DESIGNPATH_EVENT_FIELDS = 32,
    DESIGNPATH_FIELDS = DESIGNPATH_EVENT_FIELDS * DESIGNFIT_LINES,
    DESIGNPATH_EXAMPLES = 2048,
    DESIGNPATH_RULES = 4096
};

typedef struct designpath_field {
    uint32_t event;
    uint32_t field;
} designpath_field;

typedef struct designpath_design {
    const designfit_tree *tree;
    const designpath_field *fields;
    uint32_t field_count;
} designpath_design;

typedef enum designpath_role { DESIGNPATH_GIVEN = 0, DESIGNPATH_WHEN, DESIGNPATH_THEN, DESIGNPATH_NEVER } designpath_role;

typedef struct designpath_event {
    designpath_role role;
    uint32_t event;
    const uint32_t *fields;
    uint32_t field_count;
} designpath_event;

typedef struct designpath_example {
    uint32_t rule;
    const designpath_event *events;
    uint32_t event_count;
} designpath_example;

typedef enum designpath_verdict {
    DESIGNPATH_NO_VERDICT = 0,
    DESIGNPATH_UNKNOWN,
    DESIGNPATH_UNFINISHED,
    DESIGNPATH_STUCK,
    DESIGNPATH_POSSIBLE
} designpath_verdict;

typedef struct designpath_unknowns {
    uint32_t count;
    designpath_field named[DESIGNPATH_NAMED];
} designpath_unknowns;

typedef struct designpath_place {
    uint32_t module;
    uint32_t event;
    uint32_t partner;
} designpath_place;

typedef struct designpath_places {
    uint32_t count;
    designpath_place named[DESIGNPATH_NAMED];
} designpath_places;

typedef struct designpath_expected {
    uint32_t event;
    designpath_places way;
} designpath_expected;

typedef struct designpath_answer {
    designpath_verdict verdict;
    uint32_t steps;
    uint32_t last;
    uint32_t missing;
    uint32_t expected_count;
    bool has_ring;
    designpath_place ring;
    designpath_unknowns unknown;
    designpath_places lost;
    designpath_places forbidden;
    designpath_expected expected[DESIGNPATH_EVENTS];
} designpath_answer;

typedef struct designpath_set {
    const designpath_example *examples;
    const uint32_t *rules;
    uint32_t example_count;
    uint32_t rule_count;
} designpath_set;

typedef struct designpath_names {
    uint32_t count;
    uint32_t named[DESIGNPATH_NAMED];
} designpath_names;

typedef struct designpath_gaps {
    uint32_t left_out;
    designpath_names modules;
    designpath_names rules;
} designpath_gaps;

typedef enum designpath_end { DESIGNPATH_TAKEN = 0, DESIGNPATH_KEPT, DESIGNPATH_LOST } designpath_end;

typedef struct designpath_step {
    uint32_t event;
    designpath_end end;
    uint32_t receiver;
    uint32_t giver;
    uint32_t part;
    uint32_t from;
    uint32_t arrival;
} designpath_step;

typedef struct designpath_stop {
    uint32_t part;
    uint32_t event;
    uint32_t previous;
    uint32_t depth;
    uint32_t first_step;
    uint32_t step_end;
} designpath_stop;

typedef struct designpath_room {
    designpath_step steps[DESIGNPATH_STEPS];
    designpath_stop stops[DESIGNPATH_STEPS + 1];
    uint32_t queue[DESIGNPATH_STEPS + 1];
    bool seen[DESIGNPATH_STEPS + 1];
    designpath_unknowns unknown;
    uint32_t step_count;
    uint32_t stop_count;
    bool full;
} designpath_room;

__attribute__((warn_unused_result)) bool designpath_follow(const designpath_design *design, const designpath_example *example, designpath_room *room,
                                                           designpath_answer *answer);
__attribute__((warn_unused_result)) bool designpath_find_gaps(const designpath_design *design, const designpath_set *set, designpath_room *room,
                                                              designpath_gaps *gaps);

#endif
