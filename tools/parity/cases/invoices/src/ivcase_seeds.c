#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/invoices/base_empty.h"
#include "tools/parity/cases/invoices/base_full.h"
#include "tools/parity/cases/invoices/base_typical.h"
#include "tools/parity/cases/invoices/ivcase_cases.h"

const char *const ivcase_seed_names[3] = {"empty", "typical", "full"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    ivcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {IVCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {IVCASE_FULL, parity_seed_full, &parity_seed_full_len},
};

bool ivcase_seed_raw(ivcase_seed seed, core_str_t *raw) {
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
    {ivcase_base_empty, &ivcase_base_empty_len},
    {ivcase_base_typical, &ivcase_base_typical_len},
    {ivcase_base_full, &ivcase_base_full_len},
};

bool ivcase_seed_base(ivcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
