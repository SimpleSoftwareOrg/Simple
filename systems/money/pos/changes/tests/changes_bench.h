#ifndef SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_BENCH_H
#define SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/changes/changes.h"
#include "systems/money/pos/items/items.h"

enum { BENCH_NOW = 1795600000, BENCH_SYSTEM = 2, BENCH_SLOT = 2, BENCH_NO_KIND = 0xFFFF, BENCH_TAX = 2, BENCH_UNIT = 1 };

enum {
    BENCH_COCKTAILS = 5,
    BENCH_HOT = 7,
    BENCH_SOFT = 9,
    BENCH_SNACKS = 12,
    BENCH_GIN = 17,
    BENCH_ESPRESSO = 22,
    BENCH_LEMONADE = 30,
    BENCH_MOJITO = 41,
    BENCH_ORDER_COCKTAILS = 3,
    BENCH_ORDER_HOT = 7,
    BENCH_ORDER_SOFT = 1,
    BENCH_NEW_ID = 40,
    BENCH_STAND = 2
};

static const uint32_t BENCH_FIRST_LOCAL = 0x80000001u;
static const uint32_t BENCH_SECOND_LOCAL = 0x80000002u;

__attribute__((warn_unused_result)) bool changes_bench_open(void);
__attribute__((warn_unused_result)) bool bench_open_menu(void);
__attribute__((warn_unused_result)) bool bench_open_listed(void);
__attribute__((warn_unused_result)) bool bench_list_menu(void);
__attribute__((warn_unused_result)) uint32_t bench_list_count(void);
__attribute__((warn_unused_result)) evtest_kit *changes_bench_kit(void);
__attribute__((warn_unused_result)) const items_menu *changes_bench_menu(void);
__attribute__((warn_unused_result)) items_menu *changes_bench_image(void);
__attribute__((warn_unused_result)) bool changes_bench_preset_image(void);
void bench_image_clear(void);
void bench_image_group(uint32_t group, const char *name);
void bench_image_item(uint32_t pos_id, uint32_t group);
void bench_image_gone(uint32_t key);
void bench_image_category_gone(uint32_t group);
void bench_image_fill_groups(uint32_t count, uint32_t unreferenced_a, uint32_t unreferenced_b);
void changes_bench_refusing(uint16_t kind);
__attribute__((warn_unused_result)) bool changes_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) evtest_rc changes_bench_step(uint16_t kind, const void *payload, uint32_t bytes);
void changes_bench_copy(char *field, size_t bytes, const char *text);
__attribute__((warn_unused_result)) bool changes_bench_is(core_str_t text, const char *expected);

__attribute__((warn_unused_result)) uint32_t changes_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t bench_facts(void);
__attribute__((warn_unused_result)) uint16_t bench_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *changes_bench_payload(uint32_t index);
__attribute__((warn_unused_result)) pos_rejected bench_rejected(uint32_t index);
__attribute__((warn_unused_result)) uint8_t bench_reason(uint32_t index);
__attribute__((warn_unused_result)) const pos_answered_products *bench_answered_products(void);
__attribute__((warn_unused_result)) const pos_answered_categories *bench_answered_categories(void);
__attribute__((warn_unused_result)) const pos_change_set *bench_set_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_change_applied *bench_applied_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_failure *bench_failed_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_category_change_set *bench_category_set_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_category_applied *bench_category_applied_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_category_set *bench_listing_fact(uint32_t index);
__attribute__((warn_unused_result)) const pos_group *bench_group_fact(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_group_of(uint32_t index);

__attribute__((warn_unused_result)) call_request changes_bench_call(uint16_t tool);
__attribute__((warn_unused_result)) pos_put_item changes_bench_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group);
__attribute__((warn_unused_result)) evtest_rc changes_bench_put_item(const pos_put_item *put);
__attribute__((warn_unused_result)) evtest_rc changes_bench_put_name(uint32_t pos_id, const char *name);
__attribute__((warn_unused_result)) evtest_rc changes_bench_put_group(uint32_t group, const char *name);
__attribute__((warn_unused_result)) evtest_rc changes_bench_pull_complete(uint32_t last_pos_id, uint32_t count);
typedef struct bench_row {
    uint32_t pos_id;
    uint32_t prev_pos_id;
    int32_t price_cents;
    uint32_t group;
    const char *name;
} bench_row;

void changes_bench_pull(const bench_row *row);

__attribute__((warn_unused_result)) pos_request_add changes_bench_add(const char *name, int32_t price_cents, uint32_t group);
__attribute__((warn_unused_result)) pos_request_change bench_rename(uint32_t key, const char *name);
__attribute__((warn_unused_result)) pos_request_change bench_reprice(uint32_t key, int32_t price_cents);
__attribute__((warn_unused_result)) pos_request_change bench_regroup(uint32_t key, uint32_t group);
__attribute__((warn_unused_result)) pos_request_change changes_bench_sales(uint32_t key, uint8_t forbid);
__attribute__((warn_unused_result)) uint32_t bench_request_add(const pos_request_add *add);
__attribute__((warn_unused_result)) uint32_t bench_request(const pos_request_change *request);
__attribute__((warn_unused_result)) uint32_t changes_bench_done(uint32_t change, uint32_t rev, uint32_t pos_id);
__attribute__((warn_unused_result)) uint32_t changes_bench_refused(uint32_t change, uint32_t rev, const char *reason);

__attribute__((warn_unused_result)) pos_put_category bench_listing(uint32_t group, uint32_t prev_group, int32_t order);
__attribute__((warn_unused_result)) pos_request_category_add bench_category_add_request(const char *name, uint8_t mask, uint16_t order);
__attribute__((warn_unused_result)) pos_request_category_change bench_category_rename(uint32_t group, const char *name);
__attribute__((warn_unused_result)) pos_request_category_change bench_category_reorder(uint32_t group, uint16_t order);
__attribute__((warn_unused_result)) uint32_t bench_put_category_name(uint32_t group, const char *name);
__attribute__((warn_unused_result)) uint32_t changes_bench_put_category(const pos_put_category *put);
__attribute__((warn_unused_result)) uint32_t bench_list_row(uint32_t group, uint32_t prev_group, int32_t order, const char *name);
__attribute__((warn_unused_result)) uint32_t bench_complete(uint32_t last_group, uint32_t count);
__attribute__((warn_unused_result)) uint32_t bench_category_add(const char *name);
__attribute__((warn_unused_result)) uint32_t bench_category_add_ordered(const char *name, uint16_t order);
__attribute__((warn_unused_result)) uint32_t bench_category_change(const pos_request_category_change *request);
__attribute__((warn_unused_result)) uint32_t bench_category_discard(uint32_t group);
__attribute__((warn_unused_result)) uint32_t bench_category_done(uint32_t change, uint32_t rev, uint32_t group);
__attribute__((warn_unused_result)) uint32_t bench_category_refused(uint32_t change, uint32_t rev, const char *reason);

__attribute__((warn_unused_result)) const items_view *bench_view(uint32_t key);
__attribute__((warn_unused_result)) const items_change_info *changes_bench_change(uint32_t key);
__attribute__((warn_unused_result)) const items_category_info *changes_bench_category(uint32_t group);
__attribute__((warn_unused_result)) uint32_t changes_bench_key(uint32_t pos_id);
__attribute__((warn_unused_result)) uint32_t bench_raw(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) pos_rejected bench_raw_rejected(uint32_t index);
__attribute__((warn_unused_result)) uint16_t bench_raw_kind(uint32_t index);
__attribute__((warn_unused_result)) bool bench_named(uint32_t key, const char *name);
__attribute__((warn_unused_result)) bool bench_inv_is(uint32_t key, const char *inv);
__attribute__((warn_unused_result)) bool bench_category_named(uint32_t group, const char *name);
__attribute__((warn_unused_result)) bool bench_failed_is(uint32_t index, uint32_t change, const char *reason);

#endif
