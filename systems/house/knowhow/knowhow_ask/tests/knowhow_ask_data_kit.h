#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_TESTS_KNOWHOW_ASK_DATA_KIT_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_TESTS_KNOWHOW_ASK_DATA_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

extern const uint64_t knowhow_ask_dkit_page_conn;
extern const uint64_t knowhow_ask_dkit_text_conn;
extern const int64_t knowhow_ask_dkit_day_us;

__attribute__((warn_unused_result)) evtest_rc knowhow_ask_dkit_ask(uint16_t tool, uint32_t person, uint64_t conn, const char *arguments);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_reply_raw(call_reply *fixed, const unsigned char **tail);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_open(const rows_table *table, call_reply *fixed, rows_data *data, const unsigned char **tail);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_check_page(const rows_table *table, call_reply *fixed, rows_data *data, const unsigned char **tail);
__attribute__((warn_unused_result)) core_str_t knowhow_ask_dkit_cell(const rows_data *data, rows_place place, const char *name);
__attribute__((warn_unused_result)) uint32_t knowhow_ask_dkit_rows(const rows_data *data);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_contains(const unsigned char *bytes, uint32_t length, const char *needle);
void knowhow_ask_dkit_person_add(uint32_t person, const char *name, const char *email);
void knowhow_ask_dkit_person_remove(uint32_t person);
__attribute__((warn_unused_result)) core_str_t knowhow_ask_dkit_clean_keep(void *context, uint8_t kind, core_str_t text);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_cell_eq(const rows_data *data, rows_place place, const char *name, const char *want);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_absent(const rows_data *data, rows_place place, const char *name);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_refused_page(uint16_t tool, uint32_t person, const char *arguments);
__attribute__((warn_unused_result)) bool knowhow_ask_dkit_ask_open(uint16_t tool, uint32_t person, const char *arguments, rows_data *data);
__attribute__((warn_unused_result)) uint32_t knowhow_ask_dkit_text_ids(const char *reply, bool is_list, uint32_t *out, uint32_t limit);
__attribute__((warn_unused_result)) uint32_t knowhow_ask_dkit_page_ids(const rows_data *data, uint32_t *out, uint32_t limit);

#endif
