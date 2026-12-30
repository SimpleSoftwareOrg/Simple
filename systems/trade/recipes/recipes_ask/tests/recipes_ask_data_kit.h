#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_ASK_TESTS_RECIPES_ASK_DATA_KIT_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_ASK_TESTS_RECIPES_ASK_DATA_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/trade/recipes/recipes_ask/tests/recipes_ask_bench.h"

static const uint64_t RECIPES_ASK_KIT_PAGE_CONN = 13835058055282163719u;
static const uint64_t RECIPES_ASK_KIT_TEXT_CONN = 9223372036854775815u;

typedef struct recipes_ask_kit_reply {
    call_reply fixed;
    const unsigned char *tail;
} recipes_ask_kit_reply;

typedef struct recipes_ask_kit_cell_want {
    const char *name;
    const char *wanted;
} recipes_ask_kit_cell_want;

__attribute__((warn_unused_result)) bool recipes_ask_kit_send(uint16_t tool, uint64_t conn, const char *arguments, recipes_ask_kit_reply *reply);
__attribute__((warn_unused_result)) bool recipes_ask_kit_open(uint16_t tool, const char *arguments, call_reply *fixed, rows_data *data);
__attribute__((warn_unused_result)) bool recipes_ask_kit_reply_of(call_reply *fixed, const unsigned char **tail);
__attribute__((warn_unused_result)) bool recipes_ask_kit_bytes_hold(const unsigned char *bytes, uint32_t length, const char *mark);
__attribute__((warn_unused_result)) bool recipes_ask_kit_text_is(const rows_data *data, rows_place place, const char *name, const char *wanted);
__attribute__((warn_unused_result)) bool recipes_ask_kit_text_absent(const rows_data *data, rows_place place, const char *name);
__attribute__((warn_unused_result)) bool recipes_ask_kit_cells_ok(const rows_data *data, rows_place place, const recipes_ask_kit_cell_want *wants,
                                                                  size_t count);
__attribute__((warn_unused_result)) bool recipes_ask_kit_next_cells(const rows_data *data, rows_place *row, const recipes_ask_kit_cell_want *wants,
                                                                    size_t count);
__attribute__((warn_unused_result)) bool recipes_ask_kit_part_open(const rows_data *data, rows_place row, const char *wanted);
__attribute__((warn_unused_result)) bool recipes_ask_kit_empty_list(const char *arguments);
__attribute__((warn_unused_result)) bool recipes_ask_kit_not_yet(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) uint32_t recipes_ask_kit_text_ids(const char *text, uint32_t *ids, uint32_t cap);
void recipes_ask_kit_seed_count(uint32_t total);
__attribute__((warn_unused_result)) bool recipes_ask_kit_list_expect(uint32_t total, uint32_t rows_want, uint32_t rest_want);
__attribute__((warn_unused_result)) uint32_t recipes_ask_kit_count_rows(const rows_data *data);
__attribute__((warn_unused_result)) bool recipes_ask_kit_part_at(const rows_data *data, rows_place parent, uint32_t wanted_index, rows_place *found);
__attribute__((warn_unused_result)) uint32_t recipes_ask_kit_part_count(const rows_data *data, rows_place parent);
void recipes_ask_kit_deleted_item(uint32_t pos_id, uint32_t group, const char *name);
void recipes_ask_kit_marked_item(uint32_t pos_id, uint8_t status, const uint32_t groups[RECIPES_KEEP_GROUPS], const char *name);
void recipes_ask_kit_marked_article(uint32_t product, int32_t pack_milli, const char *eik, const char *code);
void recipes_ask_kit_check_page(const call_request *call, const char *text, uint32_t length);

#endif
