#ifndef LIB_MOD_LANDING_CATALOG_TESTS_LANDING_FOLD_H
#define LIB_MOD_LANDING_CATALOG_TESTS_LANDING_FOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/landowed/landowed.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { LANDING_FOLD_CHANGES = 48, LANDING_FOLD_YESES = 96, LANDING_FOLD_BUILDS = 128, LANDING_FOLD_CLEARED = 32, LANDING_FOLD_CHECKS = 16 };
enum { LANDING_FOLD_FOLDERS = 128, LANDING_FOLD_ORDER_BYTES = 4096 };

typedef struct landing_fold_place {
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t landing;
    uint32_t doubted;
} landing_fold_place;

typedef struct landing_fold_change {
    uint64_t first;
    uint32_t version;
    uint32_t seat;
    uint32_t behind;
    uint16_t class;
    uint8_t alone;
    uint8_t on_way;
} landing_fold_change;

typedef struct landing_fold_yes {
    uint64_t number;
    landing_agreed said;
    uint64_t taken;
    char folders[LANDING_FOLD_FOLDERS];
} landing_fold_yes;

typedef struct landing_fold_build {
    landing_asked asked;
    landing_told told;
    landing_red reds[LANDING_REDS_MOST];
    char question[LANDING_QUESTION_BYTES_MOST];
} landing_fold_build;

typedef struct landing_fold_check {
    uint64_t folder;
    uint32_t name_bytes;
    uint32_t known;
    char name[LANDING_NAME_BYTES_MOST];
} landing_fold_check;

typedef struct landing_fold_open {
    landing_opened said;
    landing_opened_row rows[LANDING_STACK_MOST];
} landing_fold_open;

typedef struct landing_fold {
    landing_fold_place latest;
    landing_fold_place good;
    landing_fold_open open[2];
    uint32_t way;
    uint32_t yes_count;
    uint32_t cleared_count;
    uint32_t refused;
    landing_fold_change changes[LANDING_FOLD_CHANGES];
    landing_fold_yes yeses[LANDING_FOLD_YESES];
    landing_fold_build builds[LANDING_FOLD_BUILDS];
    landing_cleared cleared[LANDING_FOLD_CLEARED];
    landing_fold_check checks[LANDING_FOLD_CHECKS];
    landowed owed;
} landing_fold;

void landing_fold_begin(landing_fold *fold);
void landing_fold_record(landing_fold *fold, uint64_t number, const ev_entry *entry, ev_bytes payload);
__attribute__((warn_unused_result)) bool landing_fold_tell(const landing_fold *fold, core_str_t what, core_buf_t *into);
__attribute__((warn_unused_result)) bool landing_fold_order(const landing_fold *fold, uint32_t line, core_buf_t *into);
__attribute__((warn_unused_result)) const landing_cleared *landing_fold_cleared(const landing_fold *fold, uint32_t build, uint32_t check);

#endif
