#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/books/base_empty.h"
#include "tools/parity/cases/books/base_full.h"
#include "tools/parity/cases/books/base_story.h"
#include "tools/parity/cases/books/base_typical.h"
#include "tools/parity/cases/books/seed_story.h"
#include "tools/parity/cases/books/bocase_cases.h"

const char *const bocase_seed_names[4] = {"empty", "typical", "full", "story"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    bocase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {BOCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {BOCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {BOCASE_STORY, bocase_seed_story, &bocase_seed_story_len},
};

bool bocase_seed_raw(bocase_seed seed, core_str_t *raw) {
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
    {bocase_base_empty, &bocase_base_empty_len},   {bocase_base_typical, &bocase_base_typical_len},
    {bocase_base_full, &bocase_base_full_len},     {bocase_base_story, &bocase_base_story_len},
};

bool bocase_seed_base(bocase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
