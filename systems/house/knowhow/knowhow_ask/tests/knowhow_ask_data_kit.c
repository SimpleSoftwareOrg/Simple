#include "lib/sim/testfit/testfit.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"

#include <stdlib.h>
#include <string.h>

#include "systems/house/foreign/house_foreign.h"

const uint64_t knowhow_ask_dkit_page_conn = 13835058055282163719u;
const uint64_t knowhow_ask_dkit_text_conn = 9223372036854775815u;
const int64_t knowhow_ask_dkit_day_us = 86400000000;

static unsigned char dkit_people_buf[256];
static char dkit_digits[ROWS_DIGITS_BYTES];

evtest_rc knowhow_ask_dkit_ask(uint16_t tool, uint32_t person, uint64_t conn, const char *arguments) {
    uint32_t length = knowhow_ask_bench_length(arguments);
    call_request call = {.ticket = {.conn = conn, .person = person, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = length};
    return knowhow_ask_bench_send(&call, arguments, length);
}

bool knowhow_ask_dkit_reply_raw(call_reply *fixed, const unsigned char **tail) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t last = knowhow_ask_bench_outputs();
    if (last == 0u || knowhow_ask_bench_output_kind(last - 1u) != KNOWHOW_CALL_REPLY) return false;
    if (!knowhow_ask_bench_output_payload(last - 1u, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return false;
    memcpy(fixed, payload, sizeof *fixed);
    if (fixed->bytes > bytes - CALL_REPLY_BYTES) return false;
    *tail = payload + CALL_REPLY_BYTES;
    return true;
}

bool knowhow_ask_dkit_open(const rows_table *table, call_reply *fixed, rows_data *data, const unsigned char **tail) {
    if (!knowhow_ask_dkit_reply_raw(fixed, tail)) return false;
    if (fixed->overflow != 0u || fixed->is_error != 0u || fixed->bytes > ROWS_TAIL_MAX) return false;
    return rows_data_open(data, *tail, fixed->bytes, table);
}

bool knowhow_ask_dkit_check_page(const rows_table *table, call_reply *fixed, rows_data *data, const unsigned char **tail) {
    rows_place found = {0};
    if (!knowhow_ask_dkit_open(table, fixed, data, tail)) return false;
    return !rows_data_unnamed(data, &found) && !rows_data_idless(data, &found);
}

core_str_t knowhow_ask_dkit_cell(const rows_data *data, rows_place place, const char *name) {
    return rows_data_text(data, place, core_str_from_cstr(name), dkit_digits);
}

uint32_t knowhow_ask_dkit_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

bool knowhow_ask_dkit_contains(const unsigned char *bytes, uint32_t length, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || needle_len > length) return false;
    for (uint32_t place = 0; place + needle_len <= length; place++) {
        if (memcmp(bytes + place, needle, needle_len) == 0) return true;
    }
    return false;
}

void knowhow_ask_dkit_person_add(uint32_t person, const char *name, const char *email) {
    people_added added = {.person = person, .name_bytes = knowhow_ask_bench_length(name) & UINT16_MAX,
                          .email_bytes = knowhow_ask_bench_length(email) & UINT16_MAX};
    uint32_t total = (sizeof added + added.name_bytes + added.email_bytes) & UINT32_MAX;
    if (total > sizeof dkit_people_buf) return;
    memcpy(dkit_people_buf, &added, sizeof added);
    memcpy(dkit_people_buf + sizeof added, name, added.name_bytes);
    memcpy(dkit_people_buf + sizeof added + added.name_bytes, email, added.email_bytes);
    testfit_sure(knowhow_ask_bench_fold(HOUSE_FOREIGN_PEOPLE_ADDED, dkit_people_buf, total) == EVTEST_OK);
}

void knowhow_ask_dkit_person_remove(uint32_t person) {
    people_removed removed = {.person = person};
    testfit_sure(knowhow_ask_bench_fold(HOUSE_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed) == EVTEST_OK);
}

core_str_t knowhow_ask_dkit_clean_keep(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

bool knowhow_ask_dkit_cell_eq(const rows_data *data, rows_place place, const char *name, const char *want) {
    core_str_t cell = knowhow_ask_dkit_cell(data, place, name);
    return cell.ptr != NULL && core_str_eq(cell, core_str_from_cstr(want));
}

bool knowhow_ask_dkit_absent(const rows_data *data, rows_place place, const char *name) {
    return knowhow_ask_dkit_cell(data, place, name).ptr == NULL;
}

bool knowhow_ask_dkit_refused_page(uint16_t tool, uint32_t person, const char *arguments) {
    call_reply fixed = {0};
    const unsigned char *tail = NULL;
    if (knowhow_ask_dkit_ask(tool, person, knowhow_ask_dkit_page_conn, arguments) != EVTEST_OK) return false;
    return knowhow_ask_dkit_reply_raw(&fixed, &tail) && fixed.is_error == 1u && fixed.bytes == 0u;
}

bool knowhow_ask_dkit_ask_open(uint16_t tool, uint32_t person, const char *arguments, rows_data *data) {
    const rows_table *table = tool == KNOWHOW_TOOL_LIST ? &knowhow_columns_list_table : &knowhow_columns_found_table;
    call_reply fixed = {0};
    const unsigned char *tail = NULL;
    if (knowhow_ask_dkit_ask(tool, person, knowhow_ask_dkit_page_conn, arguments) != EVTEST_OK) return false;
    return knowhow_ask_dkit_check_page(table, &fixed, data, &tail);
}

static bool knowhow_ask_dkit_line_id(const char *line, uint32_t *out) {
    unsigned char lead = (unsigned char)*line;
    char *end = NULL;
    unsigned long value = 0;
    if (lead < '0' || lead > '9') return false;
    value = strtoul(line, &end, 10);
    if (end == line || strncmp(end, " | ", 3) != 0) return false;
    *out = value & UINT32_MAX;
    return true;
}

uint32_t knowhow_ask_dkit_text_ids(const char *reply, bool is_list, uint32_t *out, uint32_t limit) {
    uint32_t count = 0;
    const char *cursor = strchr(reply, '\n');
    while (cursor != NULL && count < limit) {
        if (knowhow_ask_dkit_line_id(cursor + 1, &out[count])) {
            count++;
        } else if (is_list) {
            break;
        }
        cursor = strchr(cursor + 1, '\n');
    }
    return count;
}

uint32_t knowhow_ask_dkit_page_ids(const rows_data *data, uint32_t *out, uint32_t limit) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place) && count < limit) {
        char copy[16] = {0};
        core_str_t cell = knowhow_ask_dkit_cell(data, place, "id");
        if (cell.len >= sizeof copy) break;
        memcpy(copy, cell.ptr, cell.len);
        out[count] = strtoul(copy, NULL, 10) & UINT32_MAX;
        count++;
    }
    return count;
}
