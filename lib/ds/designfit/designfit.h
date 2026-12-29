#ifndef LIB_DS_DESIGNFIT_DESIGNFIT_H
#define LIB_DS_DESIGNFIT_DESIGNFIT_H

#include <stdbool.h>
#include <stdint.h>

enum { DESIGNFIT_PARTS = 64, DESIGNFIT_LINES = 1024, DESIGNFIT_FINDINGS = 64 };

#define DESIGNFIT_NONE UINT32_MAX

typedef struct designfit_part {
    uint32_t name;
    uint32_t parent;
    bool last;
    bool outside;
} designfit_part;

typedef enum designfit_way { DESIGNFIT_IN = 0, DESIGNFIT_OUT, DESIGNFIT_RECORDED } designfit_way;

typedef struct designfit_line {
    uint64_t layout;
    uint32_t part;
    uint32_t event;
    uint32_t partner;
    designfit_way way;
} designfit_line;

typedef struct designfit_give {
    uint32_t part;
    uint32_t on;
    uint32_t event;
} designfit_give;

typedef struct designfit_tree {
    const designfit_part *parts;
    const designfit_line *lines;
    const designfit_give *gives;
    uint32_t part_count;
    uint32_t line_count;
    uint32_t give_count;
} designfit_tree;

typedef enum designfit_rule {
    DESIGNFIT_NO_RULE = 0,
    DESIGNFIT_OWN_ANCESTOR,
    DESIGNFIT_EMPTY,
    DESIGNFIT_LAST_WITH_CHILDREN,
    DESIGNFIT_UPPER_OUTSIDE,
    DESIGNFIT_NO_SENDER,
    DESIGNFIT_NO_RECEIVER,
    DESIGNFIT_NO_CHILD_TAKES,
    DESIGNFIT_NO_CHILD_SENDS,
    DESIGNFIT_OTHER_LAYOUT,
    DESIGNFIT_SECOND_SENDER,
    DESIGNFIT_RING
} designfit_rule;

typedef struct designfit_finding {
    designfit_rule rule;
    uint32_t part;
    uint32_t event;
    uint32_t other;
} designfit_finding;

typedef struct designfit_report {
    uint32_t count;
    designfit_finding findings[DESIGNFIT_FINDINGS];
} designfit_report;

typedef struct designfit_room {
    uint16_t order[DESIGNFIT_LINES];
    uint16_t queue[DESIGNFIT_LINES];
    bool seen[DESIGNFIT_LINES];
} designfit_room;

typedef struct designfit_changes {
    uint32_t count;
    uint32_t names[2 * DESIGNFIT_PARTS];
} designfit_changes;

__attribute__((warn_unused_result)) bool designfit_check(const designfit_tree *tree, designfit_room *room, designfit_report *report);
__attribute__((warn_unused_result)) bool designfit_changed(const designfit_tree *old, const designfit_tree *new, designfit_changes *changes);

#endif
