#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum {
    TABLE_EVENTS = 6,
    TABLE_DOOR_KNOWN_NIGHT = 1,
    TABLE_ARENA_BYTES = 262144,
    TABLE_SYNC_MS = 30000,
    TABLE_MONTH_FIRST = 20605,
    TABLE_NIGHT_1 = 20610,
    TABLE_NIGHT_2 = 20611,
    TABLE_CLEAN = 1,
    TABLE_SOUND = 2,
    TABLE_LIGHT = 3,
    TABLE_STAGE = 4,
    TABLE_DOOR = 5,
    TABLE_POWER = 6
};

static const char TABLE_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=money\n";
static const char TABLE_NARROW[] = "/look?at=/money/2026-06/gaps&wide=412&line=38";
static const char TABLE_WIDE[] = "/look?at=/money/2026-06/gaps&wide=1200&line=38";
static const char *const table_days[TABLE_EVENTS] = {
    "2026-06-06", "2026-06-07", "2026-06-13", "2026-06-14", "2026-06-20", "2026-06-21"};
static const char *const table_nights[TABLE_EVENTS] = {
    "June One", "June Two", "June Three", "June Four", "June Five", "June Six"};

static char table_head_id[40];
static char table_lines[96];
static char table_body[PAGESERVE_PRESS_BODY_MAX];
static unsigned char table_arena_bytes[TABLE_ARENA_BYTES];

static bool table_call(const char *arguments) {
    return keys_kit_call("caller01", "money", arguments);
}

static const char *const table_steps[] = {
    "\"action\":\"add_cost_line\",\"name\":\"Cleaning\",\"how\":\"per_hour\",\"confirm\":true,\"seen\":0",
    "\"action\":\"add_cost_line\",\"name\":\"Sound\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":1",
    "\"action\":\"add_cost_line\",\"name\":\"Light\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":2",
    "\"action\":\"add_cost_line\",\"name\":\"Stage\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":3",
    "\"action\":\"add_cost_line\",\"name\":\"Door\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":4",
    "\"action\":\"add_cost_line\",\"name\":\"Power\",\"how\":\"per_month\",\"confirm\":true,\"seen\":5",
    "\"action\":\"set_cost_rate\",\"line\":\"Cleaning\",\"from\":\"2026-06-22\",\"amount\":10,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":1",
    "\"action\":\"set_usual_crew\",\"from\":\"2026-06-22\",\"lines\":[{\"line\":\"Cleaning\",\"number\":6}],\"confirm\":true,\"seen\":7",
    "\"action\":\"set_cost_rate\",\"line\":\"Sound\",\"from\":\"2026-06-01\",\"amount\":50,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":2",
    "\"action\":\"set_cost_rate\",\"line\":\"Light\",\"from\":\"2026-06-01\",\"amount\":40,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":3",
    "\"action\":\"set_cost_rate\",\"line\":\"Stage\",\"from\":\"2026-06-01\",\"amount\":30,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":4",
    "\"action\":\"set_cost_rate\",\"line\":\"Door\",\"from\":\"2026-06-01\",\"amount\":25,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":5",
    ("\"action\":\"set_cost_rate\",\"line\":\"Power\",\"from\":\"2026-06-01\",\"amount\":620,\"vat\":0,\"about\":true,"
     "\"paid\":\"bank\",\"confirm\":true,\"seen\":6"),
    "\"action\":\"set_cost_position\",\"line\":\"Sound\",\"position\":\"Sound\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":9",
    "\"action\":\"set_cost_position\",\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":10",
    "\"action\":\"set_cost_position\",\"line\":\"Stage\",\"position\":\"Stage\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":11",
    "\"action\":\"set_cost_position\",\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":12"};

static bool table_setup_lines(void) {
    for (size_t index = 0; index < sizeof table_steps / sizeof table_steps[0]; index++) {
        if (!table_call(table_steps[index])) return false;
    }
    return true;
}

static bool table_read_head_id(void) {
    if (page_kit_get(TABLE_WIDE, "page01") != 200) return false;
    const char *found = strstr(page_kit_reply, "\"id\":\"2026-06-01-");
    if (found == NULL) return false;
    found += strlen("\"id\":\"");
    size_t len = strcspn(found, "\"");
    if (len != 27u) return false;
    memcpy(table_head_id, found, len);
    table_head_id[len] = '\0';
    (void)snprintf(table_lines, sizeof table_lines, "[{\"id\":\"%s\"}]", table_head_id);
    clubd_kit_sim.client_count = 0;
    return true;
}

static bool table_stage(void) {
    if (!page_ask_start(TABLE_ON)) return false;
    keys_kit_sent.days = table_days;
    keys_kit_sent.nights = table_nights;
    keys_kit_sent.events = TABLE_EVENTS;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, TABLE_SYNC_MS) != HOSTSIM_RUNNING) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Sound\"")) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Light\"")) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Stage\"")) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Door\"")) return false;
    if (!table_setup_lines()) return false;
    clubd_kit_sim.client_count = 0;
    return table_read_head_id();
}

static const costs_book *table_book(void) {
    uint32_t bytes = 0;
    const costs_book *book = hostsim_state(&clubd_kit_sim, CLUB_MONEY, "money.costs", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool table_press_confirm(ctest_t *test, const char *body, const char *expect_ask) {
    CHECK_EQ_U64(test, page_ask_send(body, "page01"), 200);
    if (!page_kit_says("\"outcome\":\"ask\"") || !page_kit_says(expect_ask)) return false;
    if (!page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    return strcmp(page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}") == 0;
}

static const char *table_night_id(const char *day, char out[40]) {
    (void)snprintf(out, 40, "%s%s", day, table_head_id + 10);
    return out;
}

static bool table_entry_cents(uint32_t line, int32_t day, int64_t expected) {
    const costs_entry *entry = costs_entered(table_book(), &(costs_place){.line = line, .day = day});
    return entry != NULL && entry->said.amount_cents == expected;
}

static void table_check_several_saved(ctest_t *test) {
    CHECK(test, table_entry_cents(TABLE_CLEAN, TABLE_NIGHT_1, 3500));
    CHECK(test, table_entry_cents(TABLE_CLEAN, TABLE_NIGHT_2, 4000));
    CHECK(test, table_entry_cents(TABLE_SOUND, TABLE_NIGHT_1, 10000));
    CHECK(test, table_entry_cents(TABLE_LIGHT, TABLE_NIGHT_2, 4000));
    CHECK(test, table_entry_cents(TABLE_POWER, TABLE_MONTH_FIRST, 61540));
}

static void t_several_nights_lines_and_bill_saved_together(ctest_t *test) {
    char night_one[40];
    char night_two[40];
    CHECK(test, table_stage());
    int written = snprintf(
        table_body, sizeof table_body,
        "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":["
        "{\"id\":\"%s\",\"number_1\":\"3.5\",\"missing_1\":true,\"number_2\":\"2\",\"missing_2\":true},"
        "{\"id\":\"%s\",\"number_1\":\"4\",\"missing_1\":true,\"number_3\":\"1\",\"missing_3\":true}"
        "],\"lines\":%s,\"bills\":[{\"id\":\"bill-6\",\"amount\":61540,\"missing\":true}]},"
        "\"number\":\"11111111111111111111111111111111\"}",
        table_night_id("2026-06-06", night_one), table_night_id("2026-06-07", night_two), table_lines);
    CHECK(test, written > 0 && (size_t)written < sizeof table_body);
    if (table_book() == NULL) return;
    CHECK(test, table_press_confirm(test, table_body, "Power"));
    table_check_several_saved(test);
}

static void t_wrong_cell_empty_and_columns_changed_save_nothing(ctest_t *test) {
    char night_one[40];
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    (void)table_night_id("2026-06-06", night_one);
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_1\":\"abc\",\"missing_1\":true}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"22222222222222222222222222222222\"}",
                   night_one, table_lines);
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"Row 1, number_1\""));
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_1\":\"\",\"missing_1\":true}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"33333333333333333333333333333333\"}",
                   night_one, table_lines);
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("Nothing changed yet. Please fill this in."));
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_1\":\"2\",\"missing_1\":true}],"
                   "\"lines\":[{\"id\":\"2026-06-01-0000000000000000\"}],"
                   "\"bills\":[]},\"number\":\"44444444444444444444444444444444\"}", night_one);
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("The table has changed. Look again."));
    CHECK_EQ_U64(test, table_book()->n_entries, 0u);
}

static int64_t table_read_seen(void) {
    const char *mark = strstr(keys_kit_reply, "seen ");
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += 5;
    while (*mark >= '0' && *mark <= '9') {
        value = value * 10 + (int64_t)(*mark - '0');
        mark++;
    }
    return value;
}

static void table_fill_door_now(ctest_t *test) {
    char fill_one[192];
    CHECK(test, table_call("\"action\":\"set_cost\",\"line\":\"Door\",\"date\":\"2026-06-06\",\"amount\":99,\"vat\":0"));
    int64_t seen = table_read_seen();
    CHECK(test, seen >= 0);
    (void)snprintf(fill_one, sizeof fill_one,
                   "\"action\":\"set_cost\",\"line\":\"Door\",\"date\":\"2026-06-06\",\"amount\":99,\"vat\":0,\"confirm\":true,\"seen\":%lld",
                   (long long)seen);
    CHECK(test, table_call(fill_one));
}

static void table_check_filled_refused(ctest_t *test) {
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("not_done") &&
                page_kit_says("Door on 6 Jun has been filled meanwhile. Nothing changed. Look again."));
    CHECK(test, table_entry_cents(TABLE_DOOR, TABLE_NIGHT_1, 9900));
}

static void t_night_filled_meanwhile_is_refused(ctest_t *test) {
    char night_one[40];
    CHECK(test, table_stage());
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_5\":\"2\",\"missing_5\":true}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"55555555555555555555555555555555\"}",
                   table_night_id("2026-06-06", night_one), table_lines);
    if (table_book() == NULL) return;
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_ask_read_number(page_ask_number));
    table_fill_door_now(test);
    table_check_filled_refused(test);
}

static bool table_offered(uint32_t night, uint32_t col) {
    return night != TABLE_DOOR_KNOWN_NIGHT || col + 1u != TABLE_DOOR;
}

static void t_nobody_at_the_door_is_an_answer(ctest_t *test) {
    char night_one[40];
    CHECK(test, table_stage());
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_5\":\"0\",\"missing_5\":true}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"77777777777777777777777777777777\"}",
                   table_night_id("2026-06-06", night_one), table_lines);
    if (table_book() == NULL) return;
    CHECK(test, table_press_confirm(test, table_body, "0.00 EUR"));
    CHECK(test, table_entry_cents(TABLE_DOOR, TABLE_NIGHT_1, 0));
}

static void table_put_night(core_buf_t *buf, uint32_t night, uint32_t cells, uint32_t *placed) {
    char night_id[40];
    if (night > 0u) core_buf_put_char(buf, ',');
    core_buf_put_str(buf, core_str_from_cstr("{\"id\":\""));
    core_buf_put_str(buf, core_str_from_cstr(table_night_id(table_days[night], night_id)));
    core_buf_put_char(buf, '"');
    for (uint32_t col = 0u; col < 5u && *placed < cells; col++) {
        char cell[48];
        if (!table_offered(night, col)) continue;
        (void)snprintf(cell, sizeof cell, ",\"number_%u\":\"1\",\"missing_%u\":true", col + 1u, col + 1u);
        core_buf_put_str(buf, core_str_from_cstr(cell));
        (*placed)++;
    }
    core_buf_put_char(buf, '}');
}

static bool table_build_many(char *out, size_t cap, uint32_t cells) {
    core_buf_t buf;
    uint32_t placed = 0u;
    if (!core_buf_init(&buf, out, cap - 1u)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":["));
    for (uint32_t night = 0u; night < TABLE_EVENTS && placed < cells; night++) table_put_night(&buf, night, cells, &placed);
    core_buf_put_str(&buf, core_str_from_cstr("],\"lines\":"));
    core_buf_put_str(&buf, core_str_from_cstr(table_lines));
    core_buf_put_str(&buf, core_str_from_cstr(",\"bills\":["));
    if (placed < cells) core_buf_put_str(&buf, core_str_from_cstr("{\"id\":\"bill-6\",\"amount\":1000,\"missing\":true}"));
    core_buf_put_str(&buf, core_str_from_cstr("]},\"number\":\"66666666666666666666666666666666\"}"));
    if (core_buf_overflow(&buf)) return false;
    out[core_buf_len(&buf)] = '\0';
    return true;
}

static void t_over_twenty_four_cells_and_no_owner_save_nothing(ctest_t *test) {
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    CHECK(test, table_build_many(table_body, sizeof table_body, 25u));
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("One save takes 24. You have filled in 25."));
    CHECK(test, table_build_many(table_body, sizeof table_body, 30u));
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("One save takes 24. You have filled in 30."));
    CHECK_EQ_U64(test, page_ask_send(table_body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(table_body, NULL), 401);
    CHECK_EQ_U64(test, table_book()->n_entries, 0u);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0u);
}

static void table_format_one(const char *day, const char *typed, const char *number_hex) {
    char night_id[40];
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"%s\",\"number_1\":\"%s\",\"missing_1\":true}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"%s\"}",
                   table_night_id(day, night_id), typed, table_lines, number_hex);
}

static void table_check_comma_refused(ctest_t *test) {
    table_format_one("2026-06-07", "abc", "88888888888888888888888888888888");
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"Row 1, number_1\""));
    table_format_one("2026-06-07", "4.3", "99999999999999999999999999999999");
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("row 1") && page_kit_says("Cleaning"));
    CHECK_EQ_U64(test, table_book()->n_entries, 0u);
}

static void t_comma_decimal_hours_and_wrong_text_refused(ctest_t *test) {
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    table_check_comma_refused(test);
    table_format_one("2026-06-06", "4,5", "77777777777777777777777777777777");
    CHECK(test, table_press_confirm(test, table_body, "Cleaning"));
    CHECK(test, table_entry_cents(TABLE_CLEAN, TABLE_NIGHT_1, 4500));
    CHECK_EQ_U64(test, table_book()->n_entries, 1u);
}

static void t_wide_and_narrow_windows_pick_one_block_each(ctest_t *test) {
    CHECK(test, table_stage());
    CHECK_EQ_U64(test, page_kit_get(TABLE_NARROW, "page01"), 200);
    CHECK(test, page_kit_says("\"b57__") && !page_kit_says("\"b59__"));
    CHECK_EQ_U64(test, page_kit_get(TABLE_WIDE, "page01"), 200);
    CHECK(test, !page_kit_says("\"b57__") && page_kit_says("\"b59__"));
}

static bool table_check_width(uint32_t wide) {
    char address[80];
    (void)snprintf(address, sizeof address, "/look?at=/money/2026-06/gaps&wide=%u&line=38", wide);
    clubd_kit_sim.client_count = 0;
    if (page_kit_get(address, "page01") != 200) return false;
    bool has_question = page_kit_says("\"b57__");
    bool has_table = page_kit_says("\"b59__");
    if (has_question == has_table) return false;
    return wide >= 1096u ? has_table : has_question;
}

static void t_every_width_step_picks_exactly_one_block(ctest_t *test) {
    uint32_t asked = 0u;
    CHECK(test, table_stage());
    for (uint32_t wide = 200u; wide <= 9999u; wide += 40u) {
        if (asked > 0u && asked % 100u == 0u) page_ask_pass(60000u);
        CHECK(test, table_check_width(wide));
        asked++;
    }
    page_ask_pass(60000u);
    CHECK(test, table_check_width(1095u) && table_check_width(1096u) && table_check_width(9999u));
}

static const json_value_t *table_dm_rows(const json_value_t *data_model, core_str_t path) {
    core_str_t rest = path;
    if (rest.len > 0u && rest.ptr[0] == '/') {
        rest.ptr++;
        rest.len--;
    }
    const json_value_t *node = data_model;
    while (rest.len > 0u && node != NULL) {
        core_str_t part = {0};
        core_str_t tail = {0};
        core_str_halve(rest, core_str_from_cstr("/"), &part, &tail);
        node = json_obj_get(node, part);
        rest = tail;
    }
    return node;
}

static const json_value_t *table_save_context(const json_value_t *components) {
    for (size_t idx = 0u; idx < json_len(components); idx++) {
        const json_value_t *comp = json_at(components, idx);
        core_str_t identity = {0};
        if (json_get_str(json_obj_get(comp, core_str_from_cstr("id")), &identity) && core_str_eq(identity, core_str_from_cstr("b59__save"))) {
            return json_obj_get(json_obj_get(json_obj_get(comp, core_str_from_cstr("action")), core_str_from_cstr("event")),
                                core_str_from_cstr("context"));
        }
    }
    return NULL;
}

static bool table_write_member(core_buf_t *out, const json_value_t *obj, size_t idx, bool put_cell) {
    core_str_t key = json_key_at(obj, idx);
    core_buf_put_char(out, '"');
    core_buf_put_str(out, key);
    core_buf_put_str(out, core_str_from_cstr("\":"));
    if (put_cell) {
        core_buf_put_str(out, core_str_from_cstr("\"2\""));
        return !core_buf_overflow(out);
    }
    return json_write(out, json_at(obj, idx));
}

static bool table_write_row(core_buf_t *out, const json_value_t *row, const char *typed_key) {
    core_buf_put_char(out, '{');
    for (size_t idx = 0u; idx < json_len(row); idx++) {
        if (idx > 0u) core_buf_put_char(out, ',');
        bool put_cell = typed_key != NULL && core_str_eq(json_key_at(row, idx), core_str_from_cstr(typed_key));
        if (!table_write_member(out, row, idx, put_cell)) return false;
    }
    core_buf_put_char(out, '}');
    return !core_buf_overflow(out);
}

static bool table_write_rows(core_buf_t *out, const json_value_t *rows, bool is_nights) {
    core_buf_put_char(out, '[');
    for (size_t idx = 0u; idx < json_len(rows); idx++) {
        const char *typed = NULL;
        if (idx > 0u) core_buf_put_char(out, ',');
        if (is_nights && idx == 0u) typed = "number_1";
        if (is_nights && idx == 1u) typed = "number_2";
        if (!table_write_row(out, json_at(rows, idx), typed)) return false;
    }
    core_buf_put_char(out, ']');
    return !core_buf_overflow(out);
}

static bool table_write_ctx_field(core_buf_t *out, const json_value_t *data_model, const json_value_t *ctx, size_t idx) {
    core_str_t key = json_key_at(ctx, idx);
    core_str_t path = {0};
    if (!json_get_str(json_obj_get(json_at(ctx, idx), core_str_from_cstr("@path")), &path)) return false;
    const json_value_t *rows = table_dm_rows(data_model, path);
    if (json_type(rows) != JSON_ARRAY) return false;
    core_buf_put_char(out, '"');
    core_buf_put_str(out, key);
    core_buf_put_str(out, core_str_from_cstr("\":"));
    return table_write_rows(out, rows, core_str_eq(key, core_str_from_cstr("nights")));
}

static bool table_build_from_look(const json_value_t *surface) {
    const json_value_t *data_model = json_obj_get(surface, core_str_from_cstr("dataModel"));
    const json_value_t *ctx = table_save_context(json_obj_get(surface, core_str_from_cstr("components")));
    core_buf_t out;
    if (data_model == NULL || ctx == NULL || !core_buf_init(&out, table_body, sizeof table_body - 1u)) return false;
    core_buf_put_str(&out, core_str_from_cstr("{\"tap\":\"money.fill_costs\",\"fields\":{"));
    for (size_t idx = 0u; idx < json_len(ctx); idx++) {
        if (idx > 0u) core_buf_put_char(&out, ',');
        if (!table_write_ctx_field(&out, data_model, ctx, idx)) return false;
    }
    core_buf_put_str(&out, core_str_from_cstr("},\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"));
    if (core_buf_overflow(&out)) return false;
    table_body[core_buf_len(&out)] = '\0';
    return true;
}

static bool table_look_has_sug(const json_value_t *surface) {
    const json_value_t *b59 = json_obj_get(json_obj_get(surface, core_str_from_cstr("dataModel")), core_str_from_cstr("b59"));
    const json_value_t *top = json_obj_get(json_obj_get(b59, core_str_from_cstr("sugs")), core_str_from_cstr("rows"));
    if (json_len(top) > 0u) return true;
    const json_value_t *head = json_obj_get(json_obj_get(b59, core_str_from_cstr("head")), core_str_from_cstr("rows"));
    return json_len(head) > 0u && json_len(json_obj_get(json_at(head, 0u), core_str_from_cstr("sugs"))) > 0u;
}

static const json_value_t *table_parse_reply(core_arena_t *arena) {
    const json_value_t *root = NULL;
    core_str_t first = {0};
    core_str_t rest = {0};
    core_str_t second = {0};
    json_limits_t limits = {.max_depth = 20, .max_input = PAGE_KIT_REPLY_BYTES, .max_string = 4096, .max_elements = 16384};
    core_str_halve(core_str_from_cstr(page_kit_reply), core_str_from_cstr("\n"), &first, &rest);
    core_str_halve(rest, core_str_from_cstr("\n"), &second, &rest);
    if (second.len == 0u) return NULL;
    if (json_parse(arena, second, &limits, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
    return json_obj_get(root, core_str_from_cstr("createSurface"));
}

static void table_check_page_shaped_saved(ctest_t *test) {
    CHECK(test, table_book() != NULL);
    CHECK(test, table_press_confirm(test, table_body, "Cleaning"));
    CHECK(test, table_entry_cents(TABLE_CLEAN, TABLE_NIGHT_1, 2000));
    CHECK(test, table_entry_cents(TABLE_SOUND, TABLE_NIGHT_2, 10000));
}

static void t_page_shaped_press_with_suggestion_saves(ctest_t *test) {
    core_arena_t arena;
    CHECK(test, table_stage());
    CHECK(test, core_arena_init(&arena, table_arena_bytes, sizeof table_arena_bytes));
    CHECK_EQ_U64(test, page_kit_get(TABLE_WIDE, "page01"), 200);
    const json_value_t *surface = table_parse_reply(&arena);
    CHECK(test, surface != NULL && table_look_has_sug(surface));
    CHECK(test, table_build_from_look(surface));
    table_check_page_shaped_saved(test);
}

CTEST_SUITE("page_press_table",
            {"several_nights_lines_and_bill_saved_together", t_several_nights_lines_and_bill_saved_together},
            {"wrong_cell_empty_and_columns_changed_save_nothing", t_wrong_cell_empty_and_columns_changed_save_nothing},
            {"night_filled_meanwhile_is_refused", t_night_filled_meanwhile_is_refused},
            {"nobody_at_the_door_is_an_answer", t_nobody_at_the_door_is_an_answer},
            {"over_twenty_four_cells_and_no_owner_save_nothing", t_over_twenty_four_cells_and_no_owner_save_nothing},
            {"comma_decimal_hours_and_wrong_text_refused", t_comma_decimal_hours_and_wrong_text_refused},
            {"wide_and_narrow_windows_pick_one_block_each", t_wide_and_narrow_windows_pick_one_block_each},
            {"every_width_step_picks_exactly_one_block", t_every_width_step_picks_exactly_one_block},
            {"page_shaped_press_with_suggestion_saves", t_page_shaped_press_with_suggestion_saves})
