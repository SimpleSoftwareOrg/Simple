#ifndef LIB_DS_LANDREVERT_LANDREVERT_H
#define LIB_DS_LANDREVERT_LANDREVERT_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDREVERT_RUNS = 3, LANDREVERT_A_DAY = 2, LANDREVERT_DAY_S = 86400 };

typedef enum {
    LANDREVERT_NOT_RED_WITH_IT = 1,
    LANDREVERT_NOT_GREEN_WITHOUT_IT = 2,
    LANDREVERT_UNSTEADY = 4,
    LANDREVERT_DOES_NOT_FIT = 8,
    LANDREVERT_BUILT_ON = 16,
    LANDREVERT_CHANGES_LAYOUT = 32,
    LANDREVERT_TAKES_BACK = 64,
    LANDREVERT_TWO_A_DAY = 128,
    LANDREVERT_CAME_BACK = 256,
    LANDREVERT_PROTECTED_FILE = 512
} landrevert_reason;

typedef struct landrevert_counts {
    uint32_t reds;
    uint32_t greens;
} landrevert_counts;

typedef struct landrevert_facts {
    landrevert_counts with_it;
    landrevert_counts without_it;
    uint32_t now_s;
    uint32_t taken_back;
    uint32_t taken_back_s[LANDREVERT_A_DAY];
    bool always_steady;
    bool fits;
    bool nothing_built_on_it;
    bool keeps_layouts;
    bool is_no_taking_back;
    bool never_came_back;
    bool leaves_protected_files;
} landrevert_facts;

typedef enum { LANDREVERT_READER = 0, LANDREVERT_MACHINE } landrevert_who;

typedef struct landrevert_answer {
    landrevert_who who;
    uint32_t reasons;
} landrevert_answer;

__attribute__((warn_unused_result)) landrevert_answer landrevert_may(const landrevert_facts *facts);

#endif
