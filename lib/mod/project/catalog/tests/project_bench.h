#ifndef LIB_MOD_PROJECT_CATALOG_TESTS_PROJECT_BENCH_H
#define LIB_MOD_PROJECT_CATALOG_TESTS_PROJECT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/project/catalog/project_book.h"

enum { PROJECT_BENCH_EVENTS = 48, PROJECT_BENCH_PAYLOAD = PROJECT_SET_BYTES + PROJECT_TAIL_MOST };

typedef struct project_bench_facts {
    uint32_t project;
    uint32_t version;
    const char *name;
    const char *repository;
    uint8_t state;
    uint8_t digest;
} project_bench_facts;

typedef struct project_bench_event {
    ev_head head;
    uint32_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char payload[PROJECT_BENCH_PAYLOAD];
} project_bench_event;

typedef struct project_bench_log {
    uint32_t count;
    uint32_t reserved;
    project_bench_event events[PROJECT_BENCH_EVENTS];
} project_bench_log;

__attribute__((warn_unused_result)) bool project_bench_set(project_bench_log *log, const project_bench_facts *facts);
__attribute__((warn_unused_result)) bool project_bench_held(project_bench_log *log, const project_held *event, const char *note);
void project_bench_fold(project_book *book, const project_bench_log *log, uint32_t first);
__attribute__((warn_unused_result)) project_answer project_bench_ask(const project_book *book, const project_bench_facts *facts);

#endif
