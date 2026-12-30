#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_TESTS_SUPPLY_KEEP_KIT_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_KEEP_TESTS_SUPPLY_KEEP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"

typedef struct kit_article {
    const char *eik;
    const char *code;
    uint8_t unit;
    uint8_t reserved[3];
    int32_t pack_milli;
} kit_article;

typedef struct kit_row {
    const char *code;
    int32_t cents;
    uint16_t vat_permille;
    uint8_t reserved[2];
} kit_row;

typedef struct kit_line {
    const char *code;
    int64_t quantity_milli;
    int32_t cents;
    uint8_t unit;
    uint8_t reserved[3];
} kit_line;

__attribute__((warn_unused_result)) supply_book *kit_book(void);
void supply_keep_kit_reset(void);
void supply_keep_kit_fold(uint16_t kind, const void *payload, uint32_t bytes);
void kit_supplier(const char *eik, const char *name);
void kit_article_set(const kit_article *article);
void kit_prices(const char *eik, int32_t effective, const kit_row *rows, uint8_t count);
void supply_keep_kit_lines(const char *eik, int32_t issued, const kit_line *lines, uint8_t count);
__attribute__((warn_unused_result)) const supply_article *kit_find(const char *eik, const char *code);

#endif
