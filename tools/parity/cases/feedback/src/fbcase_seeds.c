#include "tools/parity/seeds/full_venue.h"
#include "tools/parity/seeds/typical_venue.h"
#include "tools/parity/cases/feedback/base_empty.h"
#include "tools/parity/cases/feedback/base_full.h"
#include "tools/parity/cases/feedback/base_typical.h"
#include "tools/parity/cases/feedback/fbcase_cases.h"

const char *const fbcase_seed_names[3] = {"empty", "typical", "full"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    fbcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {FBCASE_TYPICAL, parity_seed_typical_venue, &parity_seed_typical_venue_len},
    {FBCASE_FULL, parity_seed_full_venue, &parity_seed_full_venue_len},
};

bool fbcase_seed_raw(fbcase_seed seed, core_str_t *raw) {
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
    {fbcase_base_empty, &fbcase_base_empty_len},
    {fbcase_base_typical, &fbcase_base_typical_len},
    {fbcase_base_full, &fbcase_base_full_len},
};

bool fbcase_seed_base(fbcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
