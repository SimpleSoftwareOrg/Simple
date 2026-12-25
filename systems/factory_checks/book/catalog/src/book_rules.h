#ifndef SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_SRC_BOOK_RULES_H
#define SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_SRC_BOOK_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_checks/book/catalog/book_records.h"

typedef struct book_sums {
    uint64_t wait_ms;
    uint64_t cpu_ms;
    uint64_t ended;
    uint32_t wait_timed;
    uint32_t cpu_timed;
    uint32_t runs;
    uint32_t reds;
    uint32_t began;
} book_sums;

bool book_digest_set(const uint8_t digest[BOOK_DIGEST_BYTES]);
bool book_git_id_sound(const uint8_t commit[BOOK_DIGEST_BYTES], bool is_short);
bool book_yes_fits(uint64_t yes, uint8_t yes_form);
bool book_sums_sound(const book_sums *sums);

#endif
