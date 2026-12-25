#ifndef LIB_MOD_LANDING_CATALOG_SRC_LANDING_PAIRS_H
#define LIB_MOD_LANDING_CATALOG_SRC_LANDING_PAIRS_H

#include <stdbool.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct landing_pairs {
    const ev_entry *entry;
    bool (*fits)(ev_bytes payload);
} landing_pairs;

extern const landing_pairs landing_change_pairs[], landing_proof_pairs[], landing_line_pairs[];

#endif
