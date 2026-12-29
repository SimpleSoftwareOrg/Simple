#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_ROWS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_ROWS_H

#include <stddef.h>
#include <stdint.h>
#include "systems/posting/system/tests/posting_kit_type.h"


enum {
    SHEET_ROWS_NEW = 1,
    SHEET_ROWS_SELF = 2,
    SHEET_ROWS_LIVE = 4,
    SHEET_ROWS_HELD = 8,
    SHEET_ROWS_AGAIN = 16,
    SHEET_ROWS_AGAIN_SELF = 32,
    SHEET_ROWS_CHANGING = 64,
    SHEET_ROWS_DOWN = 128,
    SHEET_ROWS_SENDING = 256,
    SHEET_ROWS_TAKING = 512,
    SHEET_ROWS_SETTLED = 191,
    SHEET_ROWS_ALL = 1023,
    SHEET_ROWS_DRAFTS = SHEET_ROWS_NEW | SHEET_ROWS_SELF,
    SHEET_ROWS_WITHDRAWN = SHEET_ROWS_DOWN | SHEET_ROWS_SENDING | SHEET_ROWS_TAKING,
    SHEET_ROWS_ONLINE = SHEET_ROWS_LIVE | SHEET_ROWS_HELD | SHEET_ROWS_CHANGING,
    SHEET_ROWS_LOST = SHEET_ROWS_AGAIN | SHEET_ROWS_AGAIN_SELF,
    SHEET_ROWS_TO_GO = SHEET_ROWS_DRAFTS | SHEET_ROWS_LOST | SHEET_ROWS_SENDING | SHEET_ROWS_TAKING
};

enum {
    SHEET_ROWS_START = 1800000000 + 7200 + 5 * 86400,
    SHEET_ROWS_HOUR = 9,
    SHEET_ROWS_OTHER = 42,
    SHEET_ROWS_THIRD = 43
};

typedef struct sheet_rows_row {
    const char *what;
    void (*make)(ctest_t *test);
    void (*undo)(ctest_t *test);
    uint16_t ends;
    uint16_t ends_back;
    uint16_t day;
    uint16_t day_back;
    uint16_t only;
    uint16_t reserved[3];
} sheet_rows_row;

typedef struct sheet_rows_kind {
    const char *name;
    const char *row;
    const char *why_not;
} sheet_rows_kind;

extern const sheet_rows_row SHEET_ROWS_TABLE[];
extern const size_t SHEET_ROWS_COUNT;
extern const sheet_rows_kind SHEET_ROWS_KINDS[];
extern const size_t SHEET_ROWS_KIND_COUNT;

void sheet_rows_other_draft(ctest_t *test);
__attribute__((warn_unused_result)) const char *sheet_rows_live_answer(void);

#endif
