#ifndef LIB_SIM_NASTYSERVE_TESTS_NASTYSERVE_TOY_H
#define LIB_SIM_NASTYSERVE_TESTS_NASTYSERVE_TOY_H

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/sim/nastyserve/tests/nastyserve_kit.h"

enum {
    NASTYTOY_TICK = EV_SCOPE_KINDS,
    NASTYTOY_WAKE,
    NASTYTOY_RECEIVED,
    NASTYTOY_REFUSED,
    NASTYTOY_CLOSED,
    NASTYTOY_SEND,
    NASTYTOY_ISSUER,
    NASTYTOY_STORED,
    NASTYTOY_REQUEST,
    NASTYTOY_ANSWERED,
    NASTYTOY_PLACED
};

enum { NASTYTOY_BODY_BYTES = 16384, NASTYTOY_BUDGET_MS = 10000 };

typedef struct nastytoy_plan {
    const char *host;
    const char *path;
    uint32_t orders;
    bool repeats;
} nastytoy_plan;

typedef struct nastytoy_book {
    uint64_t placed;
    uint64_t asked;
    uint64_t paid;
    uint64_t timed_out;
    uint64_t failed;
    uint64_t messages;
    int64_t message_us;
} nastytoy_book;

typedef struct nastytoy_answer {
    outcall_answered fixed;
    core_str_t body;
    int64_t time_us;
} nastytoy_answer;

extern hostsim nastytoy_sim;
extern nastytoy_plan nastytoy_given;

__attribute__((warn_unused_result)) const evhost_config *nastytoy_hosting(void);

__attribute__((warn_unused_result)) bool nastytoy_open(const nastytoy_plan *plan, nastyserve_config *config);
__attribute__((warn_unused_result)) bool nastytoy_run(void);
__attribute__((warn_unused_result)) const nastytoy_book *nastytoy_book_of(void);
__attribute__((warn_unused_result)) bool nastytoy_told(uint32_t number, nastytoy_answer *answer);
__attribute__((warn_unused_result)) bool nastytoy_one(nastyserve_kind kind, uint32_t value, nastytoy_answer *answer);
__attribute__((warn_unused_result)) bool nastytoy_replays_same(void);

#endif
