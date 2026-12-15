#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/cash/base_empty.h"
#include "tools/parity/cases/cash/base_full.h"
#include "tools/parity/cases/cash/base_ledger.h"
#include "tools/parity/cases/cash/base_typical.h"
#include "tools/parity/cases/cash/seed_ledger.h"
#include "tools/parity/cases/cash/cscase_cases.h"

const char *const cscase_seed_names[4] = {"empty", "typical", "full", "ledger"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    cscase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {CSCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {CSCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {CSCASE_LEDGER, cscase_seed_ledger, &cscase_seed_ledger_len},
};

bool cscase_seed_raw(cscase_seed seed, core_str_t *raw) {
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
    {cscase_base_empty, &cscase_base_empty_len},
    {cscase_base_typical, &cscase_base_typical_len},
    {cscase_base_full, &cscase_base_full_len},
    {cscase_base_ledger, &cscase_base_ledger_len},
};

bool cscase_seed_base(cscase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
