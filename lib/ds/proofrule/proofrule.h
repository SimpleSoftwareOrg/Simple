#ifndef LIB_DS_PROOFRULE_PROOFRULE_H
#define LIB_DS_PROOFRULE_PROOFRULE_H

#include <stdint.h>

enum { PROOFRULE_RUNS = 1024, PROOFRULE_FINDS = 32 };

enum { PROOFRULE_REPEATS = 20, PROOFRULE_VERSIONS = 300, PROOFRULE_FEWEST_VERSIONS = 30 };

typedef enum {
    PROOFRULE_NO_TREE = 0,
    PROOFRULE_BROKEN,
    PROOFRULE_REPAIRED,
    PROOFRULE_TAKEN_OUT,
    PROOFRULE_GOOD
} proofrule_where;

typedef enum {
    PROOFRULE_NO_WORD = 0,
    PROOFRULE_RED,
    PROOFRULE_GREEN,
    PROOFRULE_DID_NOT_BUILD,
    PROOFRULE_MACHINE_FAILED
} proofrule_said;

typedef enum {
    PROOFRULE_PART_BROKEN = 1,
    PROOFRULE_PART_REPAIRED = 2,
    PROOFRULE_PART_TAKEN_OUT = 4,
    PROOFRULE_PART_STEADY = 8,
    PROOFRULE_PART_QUIET = 16,
    PROOFRULE_ALL_PARTS = 31
} proofrule_part;

typedef enum {
    PROOFRULE_NO_QUESTION = 0,
    PROOFRULE_PROVEN,
    PROOFRULE_UNSTEADY,
    PROOFRULE_NOT_BUILT,
    PROOFRULE_NOT_RED,
    PROOFRULE_OTHER_FINDING,
    PROOFRULE_NOT_GREEN,
    PROOFRULE_TOO_FEW
} proofrule_reason;

typedef struct proofrule_run {
    uint64_t tree;
    uint64_t key;
    proofrule_where where;
    proofrule_said said;
} proofrule_run;

typedef struct proofrule_question {
    const proofrule_run *runs;
    const uint64_t *finds;
    uint64_t expected;
    uint32_t count;
    uint32_t find_count;
    uint32_t versions;
    uint32_t asked;
} proofrule_question;

typedef struct proofrule_answer {
    uint64_t tree;
    proofrule_reason reason;
    uint32_t part;
    uint32_t seen;
    uint32_t needed;
    uint32_t left_out;
    uint32_t quiet_versions;
    uint32_t repeats;
} proofrule_answer;

__attribute__((warn_unused_result)) proofrule_answer proofrule_judge(const proofrule_question *question);

#endif
