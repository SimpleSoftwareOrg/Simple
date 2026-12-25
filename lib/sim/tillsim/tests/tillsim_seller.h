#ifndef LIB_SIM_TILLSIM_TESTS_TILLSIM_SELLER_H
#define LIB_SIM_TILLSIM_TESTS_TILLSIM_SELLER_H

#include "lib/ds/billbook/billbook.h"
#include "lib/sim/tillsim/tillsim.h"

enum { TILLSIM_SELLER_JOBS = 8 };

typedef enum tillsim_stage {
    TILLSIM_STAGE_NONE = 0,
    TILLSIM_STAGE_OPEN,
    TILLSIM_STAGE_LINES,
    TILLSIM_STAGE_SUM,
    TILLSIM_STAGE_CLOSE,
    TILLSIM_STAGE_LOOK
} tillsim_stage;

typedef struct tillsim_job {
    int64_t began_ms;
    int64_t asked_ms;
    int64_t due_cents;
    uint32_t bill;
    uint32_t sale;
    uint32_t call;
    uint32_t next_line;
    uint16_t attempt;
    uint8_t stage;
    uint8_t way;
    bool told_unknown;
} tillsim_job;

typedef struct tillsim_seller {
    tillsim till;
    billbook book;
    tillsim_job jobs[TILLSIM_SELLER_JOBS];
    uint32_t in_dispute;
    uint32_t closes_sent;
} tillsim_seller;

bool tillsim_seller_take(tillsim_seller *seller, uint32_t bill, int64_t now_ms);
void tillsim_seller_tick(tillsim_seller *seller, int64_t now_ms);

#endif
