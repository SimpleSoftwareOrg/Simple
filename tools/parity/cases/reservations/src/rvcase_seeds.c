#include "tools/parity/seeds/full_venue.h"
#include "tools/parity/seeds/typical_venue.h"
#include "tools/parity/cases/reservations/base_empty.h"
#include "tools/parity/cases/reservations/base_full.h"
#include "tools/parity/cases/reservations/base_pool.h"
#include "tools/parity/cases/reservations/base_top.h"
#include "tools/parity/cases/reservations/base_typical.h"
#include "tools/parity/cases/reservations/rvcase_cases.h"
#include "tools/parity/cases/reservations/seed_pool.h"
#include "tools/parity/cases/reservations/seed_top.h"

const char *const rvcase_seed_names[5] = {"empty", "typical", "full", "pool", "top"};

static const struct {
    rvcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {RVCASE_TYPICAL, parity_seed_typical_venue, &parity_seed_typical_venue_len},
    {RVCASE_FULL, parity_seed_full_venue, &parity_seed_full_venue_len},
    {RVCASE_POOL, rvcase_seed_pool, &rvcase_seed_pool_len},
    {RVCASE_TOP, rvcase_seed_top, &rvcase_seed_top_len},
};

bool rvcase_seed_raw(rvcase_seed seed, core_str_t *raw) {
    for (size_t index = 0; index < sizeof raws / sizeof raws[0]; index++) {
        if (raws[index].seed == seed) {
            *raw = (core_str_t){(const char *)raws[index].bytes, *raws[index].length};
            return true;
        }
    }
    return false;
}

bool rvcase_seed_base(rvcase_seed seed, core_str_t *dump) {
    switch (seed) {
    case RVCASE_EMPTY: *dump = (core_str_t){(const char *)rvcase_base_empty, rvcase_base_empty_len}; return true;
    case RVCASE_TYPICAL: *dump = (core_str_t){(const char *)rvcase_base_typical, rvcase_base_typical_len}; return true;
    case RVCASE_FULL: *dump = (core_str_t){(const char *)rvcase_base_full, rvcase_base_full_len}; return true;
    case RVCASE_POOL: *dump = (core_str_t){(const char *)rvcase_base_pool, rvcase_base_pool_len}; return true;
    case RVCASE_TOP: *dump = (core_str_t){(const char *)rvcase_base_top, rvcase_base_top_len}; return true;
    default: return false;
    }
}
