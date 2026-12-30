#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_ICASH_LINES_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_ICASH_LINES_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ICASH_LINES_MAX = 128,
    ICASH_LINES_INVENTORY_BYTES = 20,
    ICASH_LINES_BODY_MAX = 65536,
    ICASH_LINES_QUANTITY_MILLI_MAX = 1000000,
    ICASH_LINES_PRICE_CENTS_MAX = 100000000,
    ICASH_LINES_LINE_CENTS_MAX = 1000000000,
    ICASH_LINES_TOTAL_CENTS_MAX = 1000000000,
    ICASH_LINES_UTC_OFFSET_S = 7200
};

typedef enum icash_lines_rc {
    ICASH_LINES_OK = 0,
    ICASH_LINES_BAD_ANSWER = 1,
    ICASH_LINES_REFUSED = 2,
    ICASH_LINES_ARG = 3
} icash_lines_rc;

typedef enum icash_lines_status {
    ICASH_LINES_STATUS_NORMAL = 1,
    ICASH_LINES_STATUS_DELETED = 2,
    ICASH_LINES_STATUS_POS_OPEN = 3,
    ICASH_LINES_STATUS_TEMP = 4,
    ICASH_LINES_STATUS_OTHER = 5
} icash_lines_status;

typedef enum icash_lines_kind {
    ICASH_LINES_KIND_SALE = 1,
    ICASH_LINES_KIND_REFUND = 2,
    ICASH_LINES_KIND_OTHER = 3
} icash_lines_kind;

typedef struct icash_lines_line {
    char inventory[ICASH_LINES_INVENTORY_BYTES];
    int32_t quantity_milli;
    int32_t unit_cents;
    int32_t line_cents;
    uint8_t status;
} icash_lines_line;

typedef struct icash_lines_receipt {
    uint32_t operation;
    uint32_t cash_register;
    int64_t complete_utc;
    uint8_t status;
    uint8_t kind;
    uint16_t count;
    bool more;
    bool total_known;
    int32_t total_cents;
    icash_lines_line lines[ICASH_LINES_MAX];
} icash_lines_receipt;

__attribute__((warn_unused_result)) icash_lines_rc icash_lines_parse(const unsigned char *body, uint32_t bytes, icash_lines_receipt *receipt);
__attribute__((warn_unused_result)) uint8_t icash_lines_count(const icash_lines_receipt *receipt);

#endif
