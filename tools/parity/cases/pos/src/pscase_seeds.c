#include "tools/parity/seeds/full.h"
#include "tools/parity/seeds/typical.h"
#include "tools/parity/cases/pos/base_empty.h"
#include "tools/parity/cases/pos/base_full.h"
#include "tools/parity/cases/pos/base_bulk.h"
#include "tools/parity/cases/pos/base_menu.h"
#include "tools/parity/cases/pos/base_typical.h"
#include "tools/parity/cases/pos/seed_bulk.h"
#include "tools/parity/cases/pos/seed_menu.h"
#include "tools/parity/cases/pos/pscase_cases.h"

const char *const pscase_seed_names[5] = {"empty", "typical", "full", "menu", "bulk"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

static const struct {
    pscase_seed seed;
    const unsigned char *bytes;
    const size_t *length;
} raws[] = {
    {PSCASE_TYPICAL, parity_seed_typical, &parity_seed_typical_len},
    {PSCASE_FULL, parity_seed_full, &parity_seed_full_len},
    {PSCASE_MENU, pscase_seed_menu, &pscase_seed_menu_len},
    {PSCASE_BULK, pscase_seed_bulk, &pscase_seed_bulk_len},
};

bool pscase_seed_raw(pscase_seed seed, core_str_t *raw) {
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
    {pscase_base_empty, &pscase_base_empty_len},   {pscase_base_typical, &pscase_base_typical_len},
    {pscase_base_full, &pscase_base_full_len},     {pscase_base_menu, &pscase_base_menu_len},
    {pscase_base_bulk, &pscase_base_bulk_len},
};

bool pscase_seed_base(pscase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
