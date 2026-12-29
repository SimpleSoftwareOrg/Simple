#ifndef LIB_DS_GOODLINE_GOODLINE_H
#define LIB_DS_GOODLINE_GOODLINE_H

#include <stdbool.h>
#include <stdint.h>

enum { GOODLINE_TREE_BYTES = 32, GOODLINE_LANDINGS = 256, GOODLINE_MARKS = 16, GOODLINE_STRIDE = 16, GOODLINE_STEPS = 17 };
enum { GOODLINE_NAMES = 256, GOODLINE_NAME_WORDS = GOODLINE_NAMES / 32 };

typedef enum {
    GOODLINE_NO_FACT = 0,
    GOODLINE_LANDED,
    GOODLINE_BUILD_STARTED,
    GOODLINE_BUILD_ENDED,
    GOODLINE_BUILD_LOST,
    GOODLINE_CHECK_MARKED,
    GOODLINE_MARK_GONE,
    GOODLINE_RED_CLEARED,
    GOODLINE_WITHDRAWN,
    GOODLINE_LATEST_MOVED,
    GOODLINE_GOOD_MOVED
} goodline_kind;

typedef struct goodline_red {
    uint32_t check;
    bool owed;
} goodline_red;

typedef struct goodline_fact {
    goodline_kind kind;
    uint32_t landing;
    uint32_t time_s;
    uint8_t tree[GOODLINE_TREE_BYTES];
    bool repair;
    const goodline_red *reds;
    uint32_t red_count;
    uint32_t check;
    uint32_t since;
    bool green_alone;
} goodline_fact;

typedef enum { GOODLINE_NOT_BUILT = 0, GOODLINE_BUILT, GOODLINE_ANSWER_GONE } goodline_answer;

typedef struct goodline_landing {
    uint8_t tree[GOODLINE_TREE_BYTES];
    uint32_t number;
    uint32_t time_s;
    uint32_t repair;
    goodline_answer answer;
    uint32_t red_marks;
    uint32_t held;
    uint32_t unnamed;
    uint32_t named[GOODLINE_NAME_WORDS];
    uint32_t fresh;
} goodline_landing;

typedef struct goodline_span {
    uint32_t count;
    uint32_t landings[GOODLINE_STEPS];
    uint8_t older_tree[GOODLINE_TREE_BYTES];
} goodline_span;

typedef enum { GOODLINE_FREE = 0, GOODLINE_ASKED, GOODLINE_MARKED, GOODLINE_GREEN_AGAIN } goodline_state;

typedef struct goodline_mark {
    goodline_state state;
    uint32_t check;
    uint32_t green;
    uint32_t older;
    uint32_t asked;
    uint32_t fault;
    uint32_t unsteady;
} goodline_mark;

_Static_assert(sizeof(goodline_landing) == 96, "a landing is 96 bytes without a gap");
_Static_assert(sizeof(goodline_mark) == 28, "a mark is 28 bytes without a gap");

typedef enum { GOODLINE_NO_GOOD = 0, GOODLINE_GOOD_BY_BUILD, GOODLINE_GOOD_BY_HAND } goodline_stands;

typedef struct goodline {
    uint32_t newest;
    uint32_t landed;
    uint32_t building;
    uint32_t last_built;
    uint32_t built_rank;
    goodline_stands stands;
    uint32_t good;
    uint32_t good_rank;
    uint32_t doubted;
    uint8_t good_tree[GOODLINE_TREE_BYTES];
    goodline_landing landings[GOODLINE_LANDINGS];
    goodline_mark marks[GOODLINE_MARKS];
    goodline_span spans[GOODLINE_MARKS];
    uint32_t names[GOODLINE_NAMES];
} goodline;

typedef enum {
    GOODLINE_APPLIED = 0,
    GOODLINE_UNKNOWN_FACT,
    GOODLINE_NOT_THE_NEXT,
    GOODLINE_NO_SUCH_LANDING,
    GOODLINE_BUILD_RUNS,
    GOODLINE_BUILT_ALREADY,
    GOODLINE_TOO_FAR,
    GOODLINE_NOT_BUILDING,
    GOODLINE_NOT_ASKED,
    GOODLINE_OUTSIDE_SPAN,
    GOODLINE_NOT_MARKED,
    GOODLINE_OLD_GREEN,
    GOODLINE_NOT_RED,
    GOODLINE_NOT_GREEN_ALONE,
    GOODLINE_MARKED_ALREADY,
    GOODLINE_NO_ANSWER,
    GOODLINE_OLD_LATEST,
    GOODLINE_ABOVE_LATEST
} goodline_rc;

typedef struct goodline_limits {
    uint32_t landings;
    uint32_t seconds;
} goodline_limits;

typedef struct goodline_view {
    uint32_t good;
    uint32_t behind;
    uint32_t since_s;
    bool has_good;
    bool doubted;
    bool only_repairs;
} goodline_view;

__attribute__((warn_unused_result)) goodline_rc goodline_apply(goodline *line, const goodline_fact *fact);
__attribute__((warn_unused_result)) const goodline_landing *goodline_find(const goodline *line, uint32_t landing);
__attribute__((warn_unused_result)) uint32_t goodline_next_build(const goodline *line);
__attribute__((warn_unused_result)) goodline_span goodline_span_of(const goodline *line, uint32_t check);
__attribute__((warn_unused_result)) goodline_view goodline_look(const goodline *line, const goodline_limits *limits, uint32_t now_s);

#endif
