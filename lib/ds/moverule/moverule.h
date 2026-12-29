#ifndef LIB_DS_MOVERULE_MOVERULE_H
#define LIB_DS_MOVERULE_MOVERULE_H

#include <stdbool.h>
#include <stdint.h>

enum { MOVERULE_MACHINES = 24, MOVERULE_GAIN_MS = 1000, MOVERULE_LINK_USUAL = 100000000 };

static const uint32_t MOVERULE_NO_MACHINE = UINT32_MAX;
static const uint64_t MOVERULE_UNKNOWN = UINT64_MAX;
static const uint64_t MOVERULE_LINK_MOST = 1000000000000000;

typedef struct moverule_job {
    uint64_t input_bytes;
    uint32_t work_ms;
} moverule_job;

typedef struct moverule_machine {
    uint64_t missing_bytes;
    uint64_t link_bytes_per_s;
    uint64_t wait_ms;
    uint32_t speed_milli;
    bool open;
    bool fits;
} moverule_machine;

typedef struct moverule_question {
    const moverule_machine *machines;
    uint32_t count;
    moverule_job job;
} moverule_question;

typedef struct moverule_answer {
    uint64_t end_ms;
    uint32_t machine;
} moverule_answer;

__attribute__((warn_unused_result)) moverule_answer moverule_place(const moverule_question *question);

#endif
