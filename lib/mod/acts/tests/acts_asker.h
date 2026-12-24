#ifndef LIB_MOD_ACTS_TESTS_ACTS_ASKER_H
#define LIB_MOD_ACTS_TESTS_ACTS_ASKER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"

typedef struct acts_asker {
    acts_asked asked;
    acts_accepted accepted;
    uint64_t last_reference;
    uint32_t done;
    uint32_t closed;
    bool waits;
    bool heard;
} acts_asker;

uint64_t acts_asker_ask(acts_asker *asker, const acts_asked *wish, int64_t time_us);
void acts_asker_hears(acts_asker *asker);
bool acts_asker_acts(acts_asker *asker, int64_t own_clock_us);

#endif
