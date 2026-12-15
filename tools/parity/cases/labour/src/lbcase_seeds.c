#include "tools/parity/seeds/full_venue.h"
#include "tools/parity/seeds/typical_venue.h"
#include "tools/parity/cases/labour/base_empty.h"
#include "tools/parity/cases/labour/base_full.h"
#include "tools/parity/cases/labour/base_busy.h"
#include "tools/parity/cases/labour/base_scene.h"
#include "tools/parity/cases/labour/base_typical.h"
#include "tools/parity/cases/labour/seed_busy.h"
#include "tools/parity/cases/labour/seed_scene.h"
#include "tools/parity/cases/labour/lbcase_cases.h"

const char *const lbcase_seed_names[5] = {"empty", "typical", "full", "scene", "busy"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    lbcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {LBCASE_TYPICAL, parity_seed_typical_venue, &parity_seed_typical_venue_len},
    {LBCASE_FULL, parity_seed_full_venue, &parity_seed_full_venue_len},
    {LBCASE_SCENE, lbcase_seed_scene, &lbcase_seed_scene_len},
    {LBCASE_BUSY, lbcase_seed_busy, &lbcase_seed_busy_len},
};

bool lbcase_seed_raw(lbcase_seed seed, core_str_t *raw) {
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
    {lbcase_base_empty, &lbcase_base_empty_len},   {lbcase_base_typical, &lbcase_base_typical_len},
    {lbcase_base_full, &lbcase_base_full_len},     {lbcase_base_scene, &lbcase_base_scene_len},
    {lbcase_base_busy, &lbcase_base_busy_len},
};

bool lbcase_seed_base(lbcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
