#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_SHEET_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { POSTING_ASK_SHEET_KIT_HEX = 65 };

typedef struct posting_ask_sheet_kit {
    const void *(*state)(const char *selector);
    int64_t now_us;
} posting_ask_sheet_kit;

__attribute__((warn_unused_result)) bool posting_ask_sheet_kit_hash(const posting_ask_sheet_kit *kit, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                    uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_sheet_kit_hex(const posting_ask_sheet_kit *kit, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                   char out_hex[POSTING_ASK_SHEET_KIT_HEX]);

#endif
