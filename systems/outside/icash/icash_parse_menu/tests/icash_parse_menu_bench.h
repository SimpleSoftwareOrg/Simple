#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_TESTS_ICASH_PARSE_MENU_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_TESTS_ICASH_PARSE_MENU_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_menu/icash_parse_menu.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum {
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 81,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES + 1,
    BENCH_CALL = 3,
    BENCH_SERVICE = 1,
    BENCH_NOW = 1830002400,
    BENCH_DOC_BYTES = 1048576,
    BENCH_RECORDS_CAP = 2000,
    BENCH_RECORD_BYTES = 160,
    BENCH_WALK_TICKS = 20,
    BENCH_NO_INDEX = 0x7FFFFFFF
};

typedef struct bench_record {
    uint64_t seq;
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_parsed {
    uint32_t commands;
    uint32_t steps;
    uint32_t retry_after_s;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    bool ended;
    icash_done done;
} bench_parsed;

typedef struct bench_item {
    const char *pos_id;
    const char *status;
    const char *forbid;
    const char *price;
    const char *tax;
    const char *unit;
    const char *inv;
    const char *groups;
    const char *names;
    const char *name;
} bench_item;

typedef struct bench_group {
    const char *group_id;
    const char *name;
    const char *stand;
    const char *stand_name;
    const char *comment;
    const char *image;
    const char *order;
    const char *bulmar[4];
    const char *extra_key;
    const char *extra_value;
} bench_group;

__attribute__((warn_unused_result)) bool menu_bench_reset(void);
__attribute__((warn_unused_result)) bool menu_bench_reset_queued(void);
__attribute__((warn_unused_result)) evtest_kit *menu_bench_kit(void);
__attribute__((warn_unused_result)) const icash_parse_menu_menu *menu_bench_menu(void);
__attribute__((warn_unused_result)) const icash_seen_rows *menu_bench_seen(void);
__attribute__((warn_unused_result)) const outcall_calls *menu_bench_calls(void);
void menu_bench_at(int64_t now_s);
__attribute__((warn_unused_result)) int64_t menu_bench_now(void);
void menu_bench_refusing(bool enabled);
void menu_bench_blob_missing(bool missing);
__attribute__((warn_unused_result)) uint32_t menu_bench_blob_reads(void);
__attribute__((warn_unused_result)) uint32_t menu_bench_blob_reads_most(void);
void menu_bench_set_blob(const unsigned char *hash, const unsigned char *bytes, uint32_t length);

__attribute__((warn_unused_result)) icash_arg menu_bench_arg(void);
__attribute__((warn_unused_result)) uint64_t menu_bench_go(uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) outcall_answered menu_bench_answered(uint64_t go_seq);
__attribute__((warn_unused_result)) evtest_rc menu_bench_answer_blob(const outcall_answered *answered, const char *json);
__attribute__((warn_unused_result)) evtest_rc bench_answer_inline(const outcall_answered *answered, const char *json);
__attribute__((warn_unused_result)) evtest_rc bench_answer_plain(const outcall_answered *answered, const char *status, const char *message);
__attribute__((warn_unused_result)) evtest_rc menu_bench_tick(void);
__attribute__((warn_unused_result)) evtest_rc menu_bench_tick_at(uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc menu_bench_want(uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) evtest_rc menu_bench_refused(uint64_t origin_seq, uint16_t origin_system);
__attribute__((warn_unused_result)) bench_parsed menu_bench_walk(void);
__attribute__((warn_unused_result)) bench_parsed menu_bench_parse(uint16_t operation, const icash_arg *arg, const char *json);
__attribute__((warn_unused_result)) bench_parsed bench_parse_body(uint16_t operation, const icash_arg *arg, uint16_t status, const char *json);

void menu_bench_clear(void);
void menu_bench_keep_outputs(void);
__attribute__((warn_unused_result)) uint32_t bench_records(void);
__attribute__((warn_unused_result)) const bench_record *menu_bench_record_at(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_find(uint16_t kind, uint32_t nth);
__attribute__((warn_unused_result)) bool menu_bench_output(uint16_t kind, void *into, uint32_t length);
__attribute__((warn_unused_result)) uint32_t menu_bench_count(void);
__attribute__((warn_unused_result)) uint16_t menu_bench_command_kind(uint32_t index);
__attribute__((warn_unused_result)) bool bench_command(uint32_t index, uint16_t kind, void *into, uint32_t length);
__attribute__((warn_unused_result)) bool bench_command_is(uint32_t index, uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool menu_bench_step_outputs(const uint16_t *kinds, uint32_t count);
__attribute__((warn_unused_result)) bool bench_refusal_is(uint32_t call, const char *reason);

void menu_bench_doc_begin(void);
void menu_bench_doc_put(const char *text);
__attribute__((warn_unused_result)) const char *menu_bench_doc(void);
__attribute__((warn_unused_result)) bench_item bench_item_row(const char *pos_id);
void bench_items_begin(const char *total);
void bench_items_add(const bench_item *row);
__attribute__((warn_unused_result)) bench_parsed bench_items_finish(const icash_arg *arg);
__attribute__((warn_unused_result)) const char *bench_page(uint32_t rows, uint32_t groups);
__attribute__((warn_unused_result)) bench_group bench_group_row(const char *group_id, const char *name, const char *order);
void bench_groups_begin(const char *total);
void bench_groups_add(const bench_group *row);
void bench_groups_element(const char *element);
__attribute__((warn_unused_result)) bench_parsed bench_groups_finish(const icash_arg *arg);

__attribute__((warn_unused_result)) pos_put_item menu_bench_put_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, const char *inv);
__attribute__((warn_unused_result)) pos_put_name menu_bench_put_name(uint32_t pos_id, const char *name, uint8_t flags);
__attribute__((warn_unused_result)) pos_group menu_bench_put_group(uint32_t group, const char *name, uint8_t flags);
__attribute__((warn_unused_result)) pos_put_category bench_put_category(uint32_t group, uint32_t prev_group, int32_t order, uint8_t flags);
__attribute__((warn_unused_result)) bool bench_listed_at(uint32_t index, const pos_group *name, const pos_put_category *put);

#endif
