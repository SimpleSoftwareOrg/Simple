#include "tools/parity/seeds/full_venue.h"
#include "tools/parity/seeds/typical_venue.h"
#include "tools/parity/cases/shifts/base_empty.h"
#include "tools/parity/cases/shifts/base_full.h"
#include "tools/parity/cases/shifts/base_gone.h"
#include "tools/parity/cases/shifts/base_orphan.h"
#include "tools/parity/cases/shifts/base_scene.h"
#include "tools/parity/cases/shifts/base_typical.h"
#include "tools/parity/cases/shifts/seed_gone.h"
#include "tools/parity/cases/shifts/seed_orphan.h"
#include "tools/parity/cases/shifts/seed_scene.h"
#include "tools/parity/cases/shifts/shcase_cases.h"

const char *const shcase_seed_names[6] = {"empty", "typical", "full", "scene", "orphan", "gone"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    shcase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {SHCASE_TYPICAL, parity_seed_typical_venue, &parity_seed_typical_venue_len},
    {SHCASE_FULL, parity_seed_full_venue, &parity_seed_full_venue_len},
    {SHCASE_SCENE, shcase_seed_scene, &shcase_seed_scene_len},
    {SHCASE_ORPHAN, shcase_seed_orphan, &shcase_seed_orphan_len},
    {SHCASE_GONE, shcase_seed_gone, &shcase_seed_gone_len},
};

bool shcase_seed_raw(shcase_seed seed, core_str_t *raw) {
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
    {shcase_base_empty, &shcase_base_empty_len},   {shcase_base_typical, &shcase_base_typical_len},
    {shcase_base_full, &shcase_base_full_len},     {shcase_base_scene, &shcase_base_scene_len},
    {shcase_base_orphan, &shcase_base_orphan_len}, {shcase_base_gone, &shcase_base_gone_len},
};

bool shcase_seed_base(shcase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
