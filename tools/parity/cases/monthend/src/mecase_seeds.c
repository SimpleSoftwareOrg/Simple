#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/monthend/base_empty.h"
#include "tools/parity/cases/monthend/base_full.h"
#include "tools/parity/cases/monthend/base_ledger.h"
#include "tools/parity/cases/monthend/base_typical.h"
#include "tools/parity/cases/monthend/seed_ledger.h"
#include "tools/parity/cases/monthend/mecase_cases.h"

const char *const mecase_seed_names[4] = {"empty", "typical", "full", "ledger"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    mecase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {MECASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {MECASE_FULL, parity_seed_full, &parity_seed_full_len},
    {MECASE_LEDGER, mecase_seed_ledger, &mecase_seed_ledger_len},
};

bool mecase_seed_raw(mecase_seed seed, core_str_t *raw) {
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
    {mecase_base_empty, &mecase_base_empty_len},
    {mecase_base_typical, &mecase_base_typical_len},
    {mecase_base_full, &mecase_base_full_len},
    {mecase_base_ledger, &mecase_base_ledger_len},
};

bool mecase_seed_base(mecase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
