#ifndef TOOLS_NODELAB_LABJUDGE_H
#define TOOLS_NODELAB_LABJUDGE_H

#include <stdio.h>

#include "tools/nodelab/labline.h"

enum { LAB_JOBS = 256, LAB_TRIES = 2048, LAB_KILLS = 256, LAB_DROP_TRIES = 8, LAB_LATE_MS = 5000, LAB_SIGNAL_CODE = 128 };

typedef enum labverdict { LAB_GOOD = 0, LAB_BROKEN = 1, LAB_UNREADABLE = 2 } labverdict;

typedef struct labjob {
    uint64_t number;
    uint32_t results;
    uint32_t failures;
    bool exclusive;
    bool mortal;
    bool dropped;
} labjob;

typedef struct labtry {
    labjob *job;
    uint64_t number;
    uint64_t node;
    core_str_t key;
    uint32_t starts;
    uint32_t finishes;
    uint64_t start_ms;
    uint64_t finish_ms;
    uint64_t finish_code;
    bool not_started;
    bool ended;
    uint64_t cause;
    uint64_t code;
    core_str_t digest;
} labtry;

typedef struct labkill {
    uint64_t node;
    uint64_t from_ms;
    uint64_t to_ms;
} labkill;

typedef struct labjudge {
    FILE *log;
    uint32_t faults;
    uint32_t job_count;
    uint32_t try_count;
    uint32_t kill_count;
    uint64_t record;
    labjob jobs[LAB_JOBS];
    labtry tries[LAB_TRIES];
    labkill kills[LAB_KILLS];
} labjudge;

labverdict labjudge_texts(labjudge *judge, core_str_t witness, core_str_t list);
int32_t labjudge_main(int32_t count, char **words);

#endif
