#ifndef LIB_MOD_ACTS_TESTS_ACTS_ASKER_H
#define LIB_MOD_ACTS_TESTS_ACTS_ASKER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_rules.h"

typedef struct acts_asker {
    acts_asked asked;
    acts_accepted accepted;
    acts_own_clock clock;
    uint64_t last_seq;
    uint64_t last_reference;
    uint32_t done;
    uint32_t closed;
    bool waits;
    bool heard;
} acts_asker;

__attribute__((warn_unused_result)) uint64_t acts_asker_ask(acts_asker *asker, const acts_asked *wish, int64_t time_us);
void acts_asker_hears(acts_asker *asker);
__attribute__((warn_unused_result)) acts_use acts_asker_answer(const acts_asker *asker);
__attribute__((warn_unused_result)) bool acts_asker_ticks(acts_asker *asker, int64_t time_us);

#endif
