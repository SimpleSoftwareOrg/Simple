#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"

enum { SHEET_JSON_BYTES = 16384, SHEET_WORDS_BYTES = 256, SHEET_OFFSET_S = 7200 };

static const char SHEET_KNOWN[] =
    "{\"id\":\"2026-12-04\",\"night_day\":\"2026-12-04\",\"final\":true,\"income\":\"known\",\"gross_cents\":12000,\"net_cents\":10000,"
    "\"bar_vat_known\":true,\"door_vat_known\":true,\"other_vat_known\":true,\"beyond\":false,\"known\":true,"
    "\"lines\":[{\"name\":\"\",\"cents\":3000,\"known\":true,\"estimated\":true,\"how\":\"night\",\"source\":\"rate\",\"left_out\":false,"
    "\"pay_differs\":false,\"why\":null,\"number_quarters\":null}],\"below\":[],\"loose\":[]}";

static view_costs_scratch sheet_scratch;
static unsigned char sheet_reply[ROWS_TAIL_MAX];
static char sheet_json[SHEET_JSON_BYTES];

static core_str_t sheet_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *sheet_written(int32_t day) {
    static char place[SHEET_WORDS_BYTES];
    static face_words told = {.base_offset_s = SHEET_OFFSET_S};
    const rows_words words = {.place = place, .capacity = sizeof place, .shown = sheet_shown, .context = &told,
                              .told = face_words_told, .plain = face_words_plain, .broken = core_str_from_cstr("BROKEN")};
    view_costs_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                                  .scratch = &sheet_scratch, .night = day};
    uint32_t bytes = 0;
    rows_data data;
    rows_place row = {0};
    rows_place loose = {0};
    core_buf_t out;
    json_writer_t writer;
    if (!view_costs_sheet_night_collect(&read, sheet_reply, sizeof sheet_reply, &bytes)) return "refused";
    if (!rows_data_open(&data, sheet_reply, bytes, &view_costs_sheet_night_table)) return "not open";
    if (rows_data_unnamed(&data, &loose) || rows_data_idless(&data, &loose) || !rows_data_next(&data, &row)) return "no row";
    if (!core_buf_init(&out, sheet_json, sizeof sheet_json - 1) || !json_w_init(&writer, &out)) return "no room";
    if (!rows_data_write(&data, row, &words, &writer) || !json_w_done(&writer)) return "not written";
    sheet_json[core_buf_str(&out).len] = '\0';
    return sheet_json;
}

static bool says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}

static void one_line_night(int64_t cost_cents, int64_t bar_cents, bool vat) {
    kit_reset();
    uint32_t line = kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, cost_cents, 0);
    kit_event(1, KIT_DAY, 1);
    if (vat) (void)kit_vat(2000, 900, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    kit_sales(KIT_DAY, bar_cents, 0, 0);
}

static void t_a_known_night_gives_the_income_and_each_cost(ctest_t *test) {
    one_line_night(3000, 12000, true);
    CHECK_EQ_STR(test, sheet_written(KIT_DAY), SHEET_KNOWN);
}

static void t_a_night_that_runs_is_not_final(ctest_t *test) {
    one_line_night(3000, 12000, true);
    kit_sales_state.nights[0].source = MONEY_SOURCE_RECEIPTS;
    CHECK(test, says(sheet_written(KIT_DAY), "\"final\":false,\"income\":\"known\",\"gross_cents\":12000"));
}

static void t_a_night_without_any_income_says_so(ctest_t *test) {
    one_line_night(3000, 12000, true);
    kit_sales_state.n_nights = 0;
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"final\":false,\"income\":\"none\"") && says(json, "\"gross_cents\":null,\"net_cents\":null"));
    CHECK(test, says(json, "\"known\":false"));
}

static void t_the_count_of_missing_costs_is_the_rows_of_them(ctest_t *test) {
    one_line_night(3000, 12000, true);
    uint32_t line = kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_position(line, KIT_UNNAMED);
    kit_shift(1, KIT_UNNAMED, 7, -1);
    kit_shift(1, KIT_CLEANER, 8, -1);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"beyond\":false,\"known\":false,\"lines\""));
    CHECK(test, says(json, "\"cents\":0,\"known\":false") && says(json, "\"why\":\"rate\""));
    CHECK(test, says(json, "\"loose\":[{\"persons_count\":1,\"name\":null}]"));
}

static void t_a_vat_that_is_not_entered_is_not_counted_as_a_cost(ctest_t *test) {
    one_line_night(3000, 12000, false);
    const char *json = sheet_written(KIT_DAY);
    CHECK(test, says(json, "\"income\":\"no_vat\",\"gross_cents\":12000") && says(json, "\"known\":false,\"net_cents\":null"));
    CHECK(test, says(json, "\"bar_vat_known\":false,\"door_vat_known\":true,\"other_vat_known\":true"));
    CHECK(test, says(json, "\"loose\":[]") && !says(json, "\"why\":\""));
}

static void t_a_night_out_of_range_is_refused(ctest_t *test) {
    kit_reset();
    CHECK_EQ_STR(test, sheet_written(VIEW_COSTS_SHEET_NIGHT_MIN - 1), "refused");
    CHECK_EQ_STR(test, sheet_written(VIEW_COSTS_SHEET_NIGHT_MAX + 1), "refused");
}

static void t_every_column_is_a_fact_about_pay(ctest_t *test) {
    CHECK(test, rows_table_sound(&view_costs_sheet_night_table) && rows_table_facts(&view_costs_sheet_night_table));
    for (uint32_t index = 0; index < view_costs_sheet_night_table.column_count; index++) {
        CHECK_EQ_U64(test, view_costs_sheet_night_table.columns[index].class, ROWS_CLASS_PAY);
    }
}

static void t_the_module_reads_handles_and_stores_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, view_costs_module.handler_count, 0);
    CHECK_EQ_U64(test, view_costs_module.read_count, 0);
    CHECK_EQ_U64(test, view_costs_module.selector_count, 0);
    CHECK_EQ_U64(test, view_costs_module.slot_count, 0);
    CHECK_EQ_U64(test, view_costs_module.state_bytes, 0);
}

static uint32_t night_with_line(uint8_t how, int64_t cents) {
    one_line_night(0, 12000, true);
    kit_book.n_lines = 0;
    kit_book.n_rates = 0;
    uint32_t line = kit_line(how, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, cents, 0);
    (void)kit_position(line, KIT_BAR);
    return line;
}

static void t_a_row_of_nothing_says_why(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    kit_salaried(1);
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, says(sheet_written(KIT_DAY), "\"cents\":0,\"known\":true,\"estimated\":false,\"how\":\"person_night\",\"source\":\"salary\""));
    (void)night_with_line(MONEY_COSTS_PER_NIGHT, 0);
    CHECK(test, says(sheet_written(KIT_DAY), "\"how\":\"night\",\"source\":\"free\""));
}

static void t_another_pay_at_the_shift_is_told(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    kit_shift(1, KIT_BAR, 1, 4000);
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"shifts\",\"number_quarters\":4,\"left_out\":false,\"pay_differs\":true"));
}

static void t_people_have_quarters(ctest_t *test) {
    uint32_t line = night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 12500});
    kit_book.entry[0].said.has_number = 1;
    kit_book.entry[0].said.number = 10;
    CHECK(test, says(sheet_written(KIT_DAY), "\"number_quarters\":10"));
}

static void t_an_estimate_of_a_cancelled_event_is_left_out(ctest_t *test) {
    uint32_t line = night_with_line(MONEY_COSTS_PER_PERSON_EVENT, 5000);
    (void)kit_entry((kit_said){line, KIT_DAY, 1, 0, MONEY_COSTS_ENTRY_ESTIMATED, 3000});
    kit_cancel(1);
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"cancelled\",\"left_out\":true"));
    kit_event(2, KIT_DAY, 1);
    (void)kit_entry((kit_said){line, KIT_DAY, 2, 0, MONEY_COSTS_ENTRY_REAL, 700});
    CHECK(test, says(sheet_written(KIT_DAY), "\"source\":\"entry\",\"left_out\":true"));
}

static void t_a_share_of_an_unknown_door_says_so(ctest_t *test) {
    one_line_night(0, 12000, false);
    kit_book.n_lines = 0;
    kit_book.n_rates = 0;
    uint32_t line = kit_line(MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 1000, 0);
    kit_sales_state.nights[0].door_cents = 5000;
    CHECK(test, says(sheet_written(KIT_DAY), "\"known\":false,\"estimated\":false,\"how\":\"share_of_door\",\"why\":\"entry\""));
}

static bool costs_known(void) {
    view_costs_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                                  .scratch = &sheet_scratch, .night = KIT_DAY};
    return view_costs_sheet_known(&read);
}

static void t_a_rate_alone_is_not_a_known_cost(ctest_t *test) {
    kit_reset();
    CHECK(test, !costs_known() && !view_costs_sheet_known(NULL));
    one_line_night(3000, 0, true);
    CHECK(test, !costs_known());
    (void)kit_entry((kit_said){1, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 700});
    CHECK(test, costs_known());
}

static void t_a_shift_of_the_list_is_a_known_cost(ctest_t *test) {
    (void)night_with_line(MONEY_COSTS_PER_PERSON_NIGHT, 5000);
    CHECK(test, !costs_known());
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, costs_known());
    kit_reset();
    kit_event(1, KIT_DAY, 1);
    kit_shift(1, KIT_BAR, 1, 5000);
    CHECK(test, !costs_known());
}

CTEST_SUITE("view_costs_sheet", {"a_rate_alone_is_not_known", t_a_rate_alone_is_not_a_known_cost},
            {"a_shift_is_known", t_a_shift_of_the_list_is_a_known_cost},
            {"a_row_of_nothing_says_why", t_a_row_of_nothing_says_why},
            {"another_pay_is_told", t_another_pay_at_the_shift_is_told}, {"people_have_quarters", t_people_have_quarters},
            {"a_cancelled_estimate", t_an_estimate_of_a_cancelled_event_is_left_out},
            {"a_share_of_an_unknown_door", t_a_share_of_an_unknown_door_says_so},
            {"a_module_that_does_nothing", t_the_module_reads_handles_and_stores_nothing},
            {"a_known_night", t_a_known_night_gives_the_income_and_each_cost},
            {"a_running_night", t_a_night_that_runs_is_not_final}, {"no_income", t_a_night_without_any_income_says_so},
            {"missing_count", t_the_count_of_missing_costs_is_the_rows_of_them},
            {"vat_is_not_a_cost", t_a_vat_that_is_not_entered_is_not_counted_as_a_cost},
            {"out_of_range", t_a_night_out_of_range_is_refused},
            {"every_column_is_a_fact", t_every_column_is_a_fact_about_pay})
