#ifndef TOOLS_PARITY_NEW_TESTS_NIGHTFAKE_H
#define TOOLS_PARITY_NEW_TESTS_NIGHTFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/parity/new/parity_new.h"

enum { NIGHTFAKE_RECEIPTS = 48 };

typedef struct nightfake_night {
    int64_t change_utc;
    int32_t silent_from_s;
    int32_t silent_s;
} nightfake_night;

parity_new_rc nightfake_run(const nightfake_night *night);
uint32_t nightfake_refused(void);
uint32_t nightfake_stored_once(void);
uint32_t nightfake_stored(void);
bool nightfake_had_room(void);

#endif
