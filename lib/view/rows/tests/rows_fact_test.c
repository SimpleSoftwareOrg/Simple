#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

enum { FACT_TAIL_BYTES = 512, FACT_TEXT_BYTES = 1024, FACT_COLUMNS = 7, FACT_INNER = 2, FACT_ALL = 127, FACT_CLASS = 4 };
enum { KEY_CENTS = 1, KEY_DAY, KEY_STATE, KEY_NAME, KEY_LINK, KEY_OLD };

static const rows_field fact_columns[FACT_COLUMNS] = {
    {.name = "bar_cents", .shape = 1, .key = KEY_CENTS, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = FACT_CLASS, .label = "Bar",
     .fact = "What came in at the bar"},
    {.name = "night_day", .shape = 1, .key = KEY_DAY, .kind = ROWS_COLUMN_DAY, .rank = 1, .class = 1, .label = "Day", .fact = "The day the night began"},
    {.name = "source", .shape = 1, .key = KEY_STATE, .kind = ROWS_COLUMN_STATE, .rank = 1, .class = 1, .label = "From", .fact = "Where it comes from",
     .states = "receipts totals"},
    {.name = "name", .shape = 1, .key = KEY_NAME, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Name", .fact = "Its name"},
    {.name = "to_costs", .shape = 1, .key = KEY_LINK, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Costs", .fact = "The page of its costs"},
    {.name = "old", .shape = 1, .key = KEY_OLD, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Old"},
    {.name = "open_count", .shape = FACT_INNER, .key = KEY_CENTS, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "Open",
     .fact = "How many are open"},
};
static const rows_list fact_lists[] = {{.name = "lines", .shape = FACT_INNER, .parent = 1}};
static const rows_table fact_table = {.columns = fact_columns, .lists = fact_lists, .shape = 1, .column_count = FACT_COLUMNS, .list_count = 1};

static unsigned char fact_tail[FACT_TAIL_BYTES];
static char fact_text[FACT_TEXT_BYTES];
static char fact_masked[FACT_TEXT_BYTES];
static core_buf_t fact_out;

static core_str_t fact_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static core_str_t fact_told(void *context, uint8_t kind, int64_t value) {
    (void)context;
    if (kind < ROWS_PLAIN_DAY) return core_str_from_cstr("told");
    if (kind != ROWS_PLAIN_DAY || value != 5) return (core_str_t){NULL, 0};
    return core_str_from_cstr("1970-01-06");
}

static core_str_t fact_led(void *context, core_str_t link) {
    (void)context;
    return core_str_eq(link, core_str_from_cstr("night:a")) ? core_str_from_cstr("/night/a") : (core_str_t){NULL, 0};
}

static rows fact_begin(void) {
    rows builder = {.bytes = fact_tail, .capacity = sizeof fact_tail, .data = true};
    rows_begin(&builder, 1);
    return builder;
}

static const char *fact_json_left_out(const rows *builder, uint32_t classes_left_out) {
    rows_words words = {.place = fact_masked, .capacity = sizeof fact_masked, .shown = fact_shown, .broken = core_str_from_cstr("(broken)"),
                        .told = fact_told, .led = fact_led};
    rows_bound bound = {.columns = {FACT_ALL}, .rows = 1, .classes_left_out = classes_left_out};
    json_writer_t writer;
    rows_data data;
    if (builder->overflow || !rows_data_open(&data, fact_tail, builder->used, &fact_table)) return "not opened";
    if (!core_buf_init(&fact_out, fact_text, sizeof fact_text) || !json_w_init(&writer, &fact_out)) return "no writer";
    return rows_data_write_bound(&data, &bound, &words, &writer) ? core_buf_cstr(&fact_out) : "not written";
}

static const char *fact_json(const rows *builder) {
    return fact_json_left_out(builder, 0);
}

static void t_a_fact_is_its_plain_value_and_an_old_column_its_words(ctest_t *test) {
    rows builder = fact_begin();
    rows_cents(&builder, KEY_CENTS, -431050);
    rows_unsigned(&builder, KEY_DAY, 5);
    rows_text(&builder, KEY_STATE, core_str_from_cstr("totals"));
    rows_text(&builder, KEY_NAME, core_str_from_cstr("A name"));
    rows_text(&builder, KEY_LINK, core_str_from_cstr("night:a"));
    rows_cents(&builder, KEY_OLD, 5);
    CHECK_EQ_STR(test, fact_json(&builder), "[{\"bar_cents\":-431050,\"night_day\":\"1970-01-06\",\"source\":\"totals\",\"name\":\"A name\","
                                            "\"to_costs\":\"/night/a\",\"old\":\"told\",\"lines\":[]}]");
}

static void t_nothing_is_not_the_same_as_not_known(ctest_t *test) {
    rows builder = fact_begin();
    rows_cents(&builder, KEY_CENTS, 0);
    rows_begin(&builder, FACT_INNER);
    CHECK_EQ_STR(test, fact_json(&builder), "[{\"bar_cents\":0,\"night_day\":null,\"source\":null,\"name\":null,\"to_costs\":null,"
                                            "\"lines\":[{\"open_count\":null}]}]");
}

static void t_what_is_not_known_comes_after_what_is_known(ctest_t *test) {
    rows builder = fact_begin();
    rows_text(&builder, KEY_NAME, core_str_from_cstr("A name"));
    CHECK_EQ_STR(test, fact_json(&builder), "[{\"name\":\"A name\",\"bar_cents\":null,\"night_day\":null,\"source\":null,\"to_costs\":null,"
                                            "\"lines\":[]}]");
}

static void t_what_a_person_may_not_see_is_not_there(ctest_t *test) {
    rows builder = fact_begin();
    CHECK_EQ_STR(test, fact_json_left_out(&builder, UINT32_C(1) << FACT_CLASS),
                 "[{\"night_day\":null,\"source\":null,\"name\":null,\"to_costs\":null,\"lines\":[]}]");
}

static void t_a_link_that_leads_nowhere_is_not_known(ctest_t *test) {
    rows builder = fact_begin();
    rows_text(&builder, KEY_LINK, core_str_from_cstr("night:b"));
    CHECK(test, strstr(fact_json(&builder), "\"to_costs\":null") != NULL);
}

static void t_a_word_outside_the_list_or_a_day_that_is_none_is_refused(ctest_t *test) {
    rows builder = fact_begin();
    rows_text(&builder, KEY_STATE, core_str_from_cstr("bills"));
    CHECK_EQ_STR(test, fact_json(&builder), "not written");
    builder = fact_begin();
    rows_unsigned(&builder, KEY_DAY, 6);
    CHECK_EQ_STR(test, fact_json(&builder), "not written");
    builder = fact_begin();
    rows_cents(&builder, KEY_CENTS, INT64_MAX);
    CHECK_EQ_STR(test, fact_json(&builder), "not written");
}

static bool fact_sound(rows_field column) {
    rows_table table = {.columns = &column, .shape = 1, .column_count = 1};
    return rows_table_sound(&table);
}

static bool fact_goes_with(uint32_t place, const char *with) {
    static rows_field columns[FACT_COLUMNS];
    rows_table table = fact_table;
    memcpy(columns, fact_columns, sizeof columns);
    columns[place].with = with;
    table.columns = columns;
    return rows_table_sound(&table);
}

static void t_a_fact_names_facts_that_go_with_it(ctest_t *test) {
    enum { OLD = 5, INNER = 6 };
    static const char *const wrong[] = {"", "bar_cents", "old", "nothing", "source source", "source  night_day", "open_count", "Source"};
    CHECK(test, fact_goes_with(0, "source"));
    CHECK(test, fact_goes_with(0, "source night_day"));
    CHECK(test, fact_goes_with(INNER, "source"));
    CHECK(test, !fact_goes_with(OLD, "source"));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, !fact_goes_with(0, wrong[index]));
    CHECK(test, rows_fact_beside(&fact_table, &fact_columns[INNER], core_str_from_cstr("source")) == &fact_columns[2]);
    CHECK(test, rows_fact_beside(&fact_table, &fact_columns[0], core_str_from_cstr("open_count")) == NULL);
}

static void t_a_fact_says_what_it_is(ctest_t *test) {
    static const struct {
        uint32_t column;
        uint8_t reserved[4];
        const char *fact;
        const char *states;
    } broken[] = {
        {.column = 2, .fact = "Where it comes from"},
        {.column = 2, .fact = "Where it comes from", .states = "one two one"},
        {.column = 2, .fact = "Where it comes from", .states = "one  two"},
        {.column = 2, .fact = "Where it comes from", .states = "one "},
        {.column = 2, .fact = "Where it comes from", .states = "One"},
        {.column = 0, .fact = "What came in at the bar", .states = "one"},
        {.column = 0, .fact = ""},
        {.column = 0, .fact = "Ends with a stop."},
        {.column = 0, .states = "one"},
    };
    CHECK(test, fact_sound(fact_columns[2]) && fact_sound(fact_columns[0]));
    for (size_t index = 0; index < sizeof broken / sizeof *broken; index++) {
        rows_field column = fact_columns[broken[index].column];
        column.fact = broken[index].fact;
        column.states = broken[index].states;
        CHECK(test, !fact_sound(column));
    }
}

static void t_a_table_of_facts_has_no_other_column(ctest_t *test) {
    rows_table table = {.columns = fact_columns, .shape = 1, .column_count = KEY_LINK};
    CHECK(test, rows_table_facts(&table));
    table.column_count = KEY_OLD;
    CHECK(test, rows_table_told(&table) && !rows_table_facts(&table));
}

static void t_a_state_is_one_word_of_its_list(ctest_t *test) {
    CHECK(test, rows_state_known(&fact_columns[2], core_str_from_cstr("receipts")));
    CHECK(test, rows_state_known(&fact_columns[2], core_str_from_cstr("totals")));
    CHECK(test, !rows_state_known(&fact_columns[2], core_str_from_cstr("receipts totals")));
    CHECK(test, !rows_state_known(&fact_columns[2], core_str_from_cstr("")));
    CHECK(test, !rows_state_known(&fact_columns[0], core_str_from_cstr("receipts")));
    CHECK(test, !rows_state_known(NULL, core_str_from_cstr("receipts")));
}

CTEST_SUITE("rows_fact", {"a_fact_is_its_plain_value_and_an_old_column_its_words",
            t_a_fact_is_its_plain_value_and_an_old_column_its_words},
           {"nothing_is_not_the_same_as_not_known", t_nothing_is_not_the_same_as_not_known},
           {"what_is_not_known_comes_after_what_is_known", t_what_is_not_known_comes_after_what_is_known},
           {"what_a_person_may_not_see_is_not_there", t_what_a_person_may_not_see_is_not_there},
           {"a_link_that_leads_nowhere_is_not_known", t_a_link_that_leads_nowhere_is_not_known},
           {"a_word_outside_the_list_or_a_day_that_is_none_is_refused",
            t_a_word_outside_the_list_or_a_day_that_is_none_is_refused},
           {"a_fact_says_what_it_is", t_a_fact_says_what_it_is},
            {"a_fact_names_facts_that_go_with_it", t_a_fact_names_facts_that_go_with_it},
           {"a_table_of_facts_has_no_other_column", t_a_table_of_facts_has_no_other_column},
           {"a_state_is_one_word_of_its_list", t_a_state_is_one_word_of_its_list})
