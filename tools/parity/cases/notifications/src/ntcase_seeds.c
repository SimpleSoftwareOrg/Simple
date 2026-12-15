#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/notifications/base_empty.h"
#include "tools/parity/cases/notifications/base_full.h"
#include "tools/parity/cases/notifications/base_many.h"
#include "tools/parity/cases/notifications/base_story.h"
#include "tools/parity/cases/notifications/base_typical.h"
#include "tools/parity/cases/notifications/seed_many.h"
#include "tools/parity/cases/notifications/seed_story.h"
#include "tools/parity/cases/notifications/ntcase_cases.h"

const char *const ntcase_seed_names[5] = {"empty", "typical", "full", "story", "many"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    ntcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {NTCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {NTCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {NTCASE_STORY, ntcase_seed_story, &ntcase_seed_story_len},
    {NTCASE_MANY, ntcase_seed_many, &ntcase_seed_many_len},
};

bool ntcase_seed_raw(ntcase_seed seed, core_str_t *raw) {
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
    {ntcase_base_empty, &ntcase_base_empty_len},   {ntcase_base_typical, &ntcase_base_typical_len},
    {ntcase_base_full, &ntcase_base_full_len},     {ntcase_base_story, &ntcase_base_story_len},
    {ntcase_base_many, &ntcase_base_many_len},
};

bool ntcase_seed_base(ntcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
