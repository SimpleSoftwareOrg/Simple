#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum {
    TABLE_EVENTS = 6,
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

static const char TABLE_LINES[] =
    "[{\"id\":\"col-1\",\"place\":1,\"name\":\"Cleaning\",\"unit\":\"hours\",\"month_day\":\"2026-06-01\",\"vat_known\":true},"
    "{\"id\":\"col-2\",\"place\":2,\"name\":\"Sound\",\"unit\":\"people\",\"month_day\":\"2026-06-01\",\"vat_known\":true},"
    "{\"id\":\"col-3\",\"place\":3,\"name\":\"Light\",\"unit\":\"people\",\"month_day\":\"2026-06-01\",\"vat_known\":true},"
    "{\"id\":\"col-4\",\"place\":4,\"name\":\"Stage\",\"unit\":\"people\",\"month_day\":\"2026-06-01\",\"vat_known\":true},"
    "{\"id\":\"col-5\",\"place\":5,\"name\":\"Door\",\"unit\":\"people\",\"month_day\":\"2026-06-01\",\"vat_known\":true}]";

static char table_body[PAGESERVE_PRESS_BODY_MAX];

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
    "\"action\":\"set_cost_rate\",\"line\":\"Power\",\"from\":\"2026-06-01\",\"amount\":620,\"vat\":0,\"about\":true,\"paid\":\"bank\",\"confirm\":true,\"seen\":6",
    "\"action\":\"set_cost_position\",\"line\":\"Sound\",\"position\":\"Sound\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":14",
    "\"action\":\"set_cost_position\",\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":15",
    "\"action\":\"set_cost_position\",\"line\":\"Stage\",\"position\":\"Stage\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":16",
    "\"action\":\"set_cost_position\",\"line\":\"Door\",\"position\":\"Door\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":17"};

static bool table_setup_lines(void) {
    for (size_t index = 0; index < sizeof table_steps / sizeof table_steps[0]; index++) {
        if (!table_call(table_steps[index])) return false;
    }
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
    return true;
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

static void t_several_nights_lines_and_bill_saved_together(ctest_t *test) {
    int written = snprintf(
        table_body, sizeof table_body,
        "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":["
        "{\"id\":\"2026-06-06\",\"number_1\":\"3.5\",\"number_2\":\"2\"},"
        "{\"id\":\"2026-06-07\",\"number_1\":\"4\",\"number_3\":\"1\"}"
        "],\"lines\":%s,\"bills\":[{\"id\":\"bill-6\",\"amount\":61540}]},"
        "\"number\":\"11111111111111111111111111111111\"}",
        TABLE_LINES);
    CHECK(test, written > 0 && (size_t)written < sizeof table_body);
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    CHECK(test, table_press_confirm(test, table_body, "Power"));
    const costs_entry *c1 = costs_entered(table_book(), &(costs_place){.line = TABLE_CLEAN, .day = TABLE_NIGHT_1});
    const costs_entry *c2 = costs_entered(table_book(), &(costs_place){.line = TABLE_CLEAN, .day = TABLE_NIGHT_2});
    const costs_entry *s1 = costs_entered(table_book(), &(costs_place){.line = TABLE_SOUND, .day = TABLE_NIGHT_1});
    const costs_entry *l2 = costs_entered(table_book(), &(costs_place){.line = TABLE_LIGHT, .day = TABLE_NIGHT_2});
    const costs_entry *bill = costs_entered(table_book(), &(costs_place){.line = TABLE_POWER, .day = TABLE_MONTH_FIRST});
    CHECK(test, c1 != NULL && c1->said.amount_cents == 3500 && c2 != NULL && c2->said.amount_cents == 4000);
    CHECK(test, s1 != NULL && s1->said.amount_cents == 10000 && l2 != NULL && l2->said.amount_cents == 4000);
    CHECK(test, bill != NULL && bill->said.amount_cents == 61540);
}

static void t_wrong_cell_empty_and_columns_changed_save_nothing(ctest_t *test) {
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"2026-06-06\",\"number_1\":\"abc\"}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"22222222222222222222222222222222\"}",
                   TABLE_LINES);
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"Row 1, number_1\""));
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"2026-06-06\",\"number_1\":\"\"}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"33333333333333333333333333333333\"}",
                   TABLE_LINES);
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("Nothing changed yet. Please fill this in."));
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"2026-06-06\",\"number_1\":\"2\"}],"
                   "\"lines\":[{\"id\":\"col-1\",\"place\":1,\"name\":\"Wrong\",\"unit\":\"hours\",\"month_day\":\"2026-06-01\",\"vat_known\":true}],"
                   "\"bills\":[]},\"number\":\"44444444444444444444444444444444\"}");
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

static void t_night_filled_meanwhile_is_refused(ctest_t *test) {
    char fill_one[192];
    (void)snprintf(table_body, sizeof table_body,
                   "{\"tap\":\"money.fill_costs\",\"fields\":{\"nights\":[{\"id\":\"2026-06-06\",\"number_2\":\"2\"}],"
                   "\"lines\":%s,\"bills\":[]},\"number\":\"55555555555555555555555555555555\"}",
                   TABLE_LINES);
    CHECK(test, table_stage());
    if (table_book() == NULL) return;
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_ask_read_number(page_ask_number));
    CHECK(test, table_call("\"action\":\"set_cost\",\"line\":\"Sound\",\"date\":\"2026-06-06\",\"amount\":99"));
    int64_t seen = table_read_seen();
    CHECK(test, seen >= 0);
    (void)snprintf(fill_one, sizeof fill_one,
                   "\"action\":\"set_cost\",\"line\":\"Sound\",\"date\":\"2026-06-06\",\"amount\":99,\"confirm\":true,\"seen\":%lld",
                   (long long)seen);
    CHECK(test, table_call(fill_one));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("Something changed meanwhile"));
    const costs_entry *sound = costs_entered(table_book(), &(costs_place){.line = TABLE_SOUND, .day = TABLE_NIGHT_1});
    CHECK(test, sound != NULL && sound->said.amount_cents == 9900);
}

static void table_put_night(core_buf_t *buf, uint32_t night, uint32_t cells, uint32_t *placed) {
    if (night > 0u) core_buf_put_char(buf, ',');
    core_buf_put_str(buf, core_str_from_cstr("{\"id\":\""));
    core_buf_put_str(buf, core_str_from_cstr(table_days[night]));
    core_buf_put_char(buf, '"');
    for (uint32_t col = 0u; col < 5u && *placed < cells; col++) {
        char cell[32];
        (void)snprintf(cell, sizeof cell, ",\"number_%u\":\"1\"", col + 1u);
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
    core_buf_put_str(&buf, core_str_from_cstr(TABLE_LINES));
    core_buf_put_str(&buf, core_str_from_cstr(",\"bills\":["));
    if (placed < cells) core_buf_put_str(&buf, core_str_from_cstr("{\"id\":\"bill-6\",\"amount\":1000}"));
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
    CHECK(test, table_build_many(table_body, sizeof table_body, 31u));
    CHECK_EQ_U64(test, page_ask_send(table_body, "page01"), 200);
    CHECK(test, page_kit_says("One save takes 24. You have filled in 31."));
    CHECK_EQ_U64(test, page_ask_send(table_body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(table_body, NULL), 401);
    CHECK_EQ_U64(test, table_book()->n_entries, 0u);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0u);
}

static void t_wide_and_narrow_windows_pick_one_block_each(ctest_t *test) {
    CHECK(test, table_stage());
    CHECK_EQ_U64(test, page_kit_get(TABLE_NARROW, "page01"), 200);
    CHECK(test, page_kit_says("gap_question") && !page_kit_says("gap_table"));
    CHECK_EQ_U64(test, page_kit_get(TABLE_WIDE, "page01"), 200);
    CHECK(test, !page_kit_says("gap_question") && page_kit_says("gap_table"));
}

CTEST_SUITE("page_press_table",
            {"several_nights_lines_and_bill_saved_together", t_several_nights_lines_and_bill_saved_together},
            {"wrong_cell_empty_and_columns_changed_save_nothing", t_wrong_cell_empty_and_columns_changed_save_nothing},
            {"night_filled_meanwhile_is_refused", t_night_filled_meanwhile_is_refused},
            {"over_twenty_four_cells_and_no_owner_save_nothing", t_over_twenty_four_cells_and_no_owner_save_nothing},
            {"wide_and_narrow_windows_pick_one_block_each", t_wide_and_narrow_windows_pick_one_block_each})
