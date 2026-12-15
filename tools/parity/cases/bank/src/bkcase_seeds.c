#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/bank/base_empty.h"
#include "tools/parity/cases/bank/base_bare.h"
#include "tools/parity/cases/bank/base_full.h"
#include "tools/parity/cases/bank/base_many.h"
#include "tools/parity/cases/bank/base_story.h"
#include "tools/parity/cases/bank/base_typical.h"
#include "tools/parity/cases/bank/seed_bare.h"
#include "tools/parity/cases/bank/seed_many.h"
#include "tools/parity/cases/bank/seed_story.h"
#include "tools/parity/cases/bank/bkcase_cases.h"

const char *const bkcase_seed_names[6] = {"empty", "typical", "full", "story", "bare", "many"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    bkcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {BKCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {BKCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {BKCASE_STORY, bkcase_seed_story, &bkcase_seed_story_len},
    {BKCASE_BARE, bkcase_seed_bare, &bkcase_seed_bare_len},
    {BKCASE_MANY, bkcase_seed_many, &bkcase_seed_many_len},
};

bool bkcase_seed_raw(bkcase_seed seed, core_str_t *raw) {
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
    {bkcase_base_empty, &bkcase_base_empty_len},   {bkcase_base_typical, &bkcase_base_typical_len},
    {bkcase_base_full, &bkcase_base_full_len},     {bkcase_base_story, &bkcase_base_story_len},
    {bkcase_base_bare, &bkcase_base_bare_len},
    {bkcase_base_many, &bkcase_base_many_len},
};

bool bkcase_seed_base(bkcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
