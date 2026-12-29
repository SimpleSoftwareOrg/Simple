#ifndef LIB_RT_EVGRAFT_TESTS_EVGRAFT_FORMKIT_H
#define LIB_RT_EVGRAFT_TESTS_EVGRAFT_FORMKIT_H

#include <stddef.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct evgraft_forms {
    const ev_system *linked;
    const ev_system *filed;
    void *table_mem;
    size_t table_bytes;
    void *state_mem;
    size_t state_bytes;
} evgraft_forms;

__attribute__((warn_unused_result)) const char *evgraft_formkit_tables(const evgraft_forms *forms);
__attribute__((warn_unused_result)) const char *evgraft_formkit_start(const evgraft_forms *forms);

#endif
