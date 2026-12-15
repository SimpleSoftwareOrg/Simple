#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/money/base_empty.h"
#include "tools/parity/cases/money/base_full.h"
#include "tools/parity/cases/money/base_crowd.h"
#include "tools/parity/cases/money/base_running.h"
#include "tools/parity/cases/money/base_unmarked.h"
#include "tools/parity/cases/money/base_week.h"
#include "tools/parity/cases/money/base_typical.h"
#include "tools/parity/cases/money/seed_crowd.h"
#include "tools/parity/cases/money/seed_running.h"
#include "tools/parity/cases/money/seed_unmarked.h"
#include "tools/parity/cases/money/seed_week.h"
#include "tools/parity/cases/money/mocase_cases.h"

const char *const mocase_seed_names[7] = {"empty", "typical", "full", "week", "running", "unmarked", "crowd"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    mocase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {MOCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {MOCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {MOCASE_WEEK, mocase_seed_week, &mocase_seed_week_len},
    {MOCASE_RUNNING, mocase_seed_running, &mocase_seed_running_len},
    {MOCASE_UNMARKED, mocase_seed_unmarked, &mocase_seed_unmarked_len},
    {MOCASE_CROWD, mocase_seed_crowd, &mocase_seed_crowd_len},
};

bool mocase_seed_raw(mocase_seed seed, core_str_t *raw) {
    for (size_t index = 0; index < sizeof raws / sizeof raws[0]; index++) {
        if (raws[index].seed == seed) {
            *raw = bytes_of(raws[index].bytes, *raws[index].length);
            return true;
        }
    }
    return false;
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {mocase_base_empty, &mocase_base_empty_len},   {mocase_base_typical, &mocase_base_typical_len},
    {mocase_base_full, &mocase_base_full_len},     {mocase_base_week, &mocase_base_week_len},
    {mocase_base_running, &mocase_base_running_len}, {mocase_base_unmarked, &mocase_base_unmarked_len},
    {mocase_base_crowd, &mocase_base_crowd_len},
};

bool mocase_seed_base(mocase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
