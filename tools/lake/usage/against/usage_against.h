#ifndef TOOLS_LAKE_USAGE_AGAINST_USAGE_AGAINST_H
#define TOOLS_LAKE_USAGE_AGAINST_USAGE_AGAINST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/ds/slotindex/slotindex.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/usage/record/usage_record.h"

enum {
    USAGE_AGAINST_GROUPS = SLOTINDEX_SLOTS,
    USAGE_AGAINST_DAYS = 7,
    USAGE_AGAINST_WORST = 5,
    USAGE_AGAINST_FITS_PPM = 50000,
    USAGE_AGAINST_LINE_BYTES = 179,
    USAGE_AGAINST_LINES = 132
};

typedef enum {
    USAGE_AGAINST_FRESH = 0,
    USAGE_AGAINST_CACHE_READ,
    USAGE_AGAINST_CACHE_WRITE,
    USAGE_AGAINST_OUTPUT,
    USAGE_AGAINST_KINDS
} usage_against_kind;

typedef enum { USAGE_AGAINST_WEEK = 0, USAGE_AGAINST_DAY, USAGE_AGAINST_SESSION, USAGE_AGAINST_SCOPES } usage_against_scope;

typedef enum {
    USAGE_AGAINST_FITS = 0,
    USAGE_AGAINST_DIFFERS,
    USAGE_AGAINST_NO_TOTAL,
    USAGE_AGAINST_NOT_COUNTED,
    USAGE_AGAINST_LOOK,
    USAGE_AGAINST_WORDS
} usage_against_word;

typedef enum {
    USAGE_AGAINST_OK = 0,
    USAGE_AGAINST_USAGE = 1,
    USAGE_AGAINST_TABLE = 2,
    USAGE_AGAINST_DAMAGED = 3,
    USAGE_AGAINST_FULL = 5,
    USAGE_AGAINST_OUTPUT_FAILED = 6
} usage_against_rc;

typedef struct usage_against_side {
    uint64_t tokens[USAGE_AGAINST_KINDS];
    uint32_t known;
} usage_against_side;

typedef struct usage_against_group {
    char key[USAGE_TEXT_BYTES + 1];
    uint8_t program;
    uint8_t scope;
    bool named;
    usage_against_side ours;
    usage_against_side theirs;
    uint64_t without[USAGE_AGAINST_KINDS];
} usage_against_group;

typedef struct usage_against {
    ports_kfs_t state;
    int32_t first_day;
    slotindex *index;
    usage_against_group *groups;
    uint32_t capacity;
    uint32_t count;
    char *text;
    size_t text_bytes;
    uint32_t line;
    uint32_t words[USAGE_AGAINST_WORDS];
    usage_answer answer;
    char week[EUTIME_DAY_TEXT_BYTES + 1];
    char day[EUTIME_DAY_TEXT_BYTES + 1];
} usage_against;

bool usage_against_ppm(uint64_t ours, uint64_t theirs, uint64_t *ppm);
usage_against_word usage_against_judge(const usage_against_group *group, uint32_t kind);

bool usage_against_start(usage_against *against);
usage_against_rc usage_against_theirs(usage_against *against, core_str_t text);
usage_against_rc usage_against_answer(usage_against *against);
usage_against_rc usage_against_run(usage_against *against);

#endif
