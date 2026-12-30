#include "ctest/ctest.h"
#include "lib/fmt/reldecl/tests/reldecl_kit.h"

#define FEE "change fee.charged fee "

typedef struct refused_row {
    const char *row;
    const char *word;
} refused_row;

static reldecl decl;
static reldecl_refusal why;
static reldecl_kit_text given;
static reldecl_kit_text written;

static bool reads(const char *rows) {
    return reldecl_read(reldecl_kit_rows(&given, rows), &decl, &why) && reldecl_kit_is(&why, RELDECL_OK, 0, "");
}

static void refuses(ctest_t *test, const char *rows, reldecl_reason reason, const char *word) {
    bool right = !reads(rows) && decl.count == 0 && reldecl_kit_is(&why, reason, 2, word);
    CHECK_EQ_STR(test, right ? "" : rows, "");
}

static void refuse_all(ctest_t *test, const refused_row *rows, size_t count, reldecl_reason reason) {
    for (size_t place = 0; place < count; place++) refuses(test, rows[place].row, reason, rows[place].word);
}

#define REFUSE_ALL(test, rows, reason) refuse_all((test), (rows), sizeof(rows) / sizeof(rows)[0], (reason))

static bool is(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void has(ctest_t *test, uint32_t place, reldecl_word word, const char *name) {
    const reldecl_row *row = &decl.rows[place];
    CHECK(test, row->word == word && row->line == place + 2u && is(row->name, name));
}

static void t_the_example_gives_these_rows(ctest_t *test) {
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, &why));
    CHECK_EQ_U64(test, decl.count, 8);
    has(test, 0, RELDECL_CHANGE, "fee.charged");
    has(test, 1, RELDECL_CHANGE, "fee.charged");
    has(test, 2, RELDECL_NEW, "fee.waived");
    has(test, 3, RELDECL_UNREAD, "fee.waived");
    has(test, 4, RELDECL_TIME, "");
    has(test, 5, RELDECL_PLACE, "orders.list");
    has(test, 6, RELDECL_SAYS, "");
    has(test, 7, RELDECL_FIGURE, "payment.failed");
    CHECK(test, is(decl.rows[1].field, "text") && decl.rows[1].range == RELDECL_RANGE_ANY && decl.rows[1].where_count == 0);
    CHECK(test, decl.rows[4].times == 4 && is(decl.rows[6].text, "Search orders by place"));
}

static void t_the_example_gives_these_values(ctest_t *test) {
    const reldecl_row *change = &decl.rows[0];
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, &why));
    CHECK(test, change->where_count == 1 && is(change->wheres[0].field, "country") && change->wheres[0].value == 250);
    CHECK(test, change->range == RELDECL_RANGE_SHARE && change->low == 40 && change->high == 55);
    CHECK(test, is(change->field, "fee") && is(change->share_of, "price"));
}

static void t_the_example_gives_this_figure(ctest_t *test) {
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, &why));
    CHECK(test, decl.rows[7].unit == RELDECL_UNIT_SHARE && decl.rows[7].worse == RELDECL_WORSE_UP && decl.rows[7].alarm == 200);
}

static void t_an_empty_declaration_allows_nothing(ctest_t *test) {
    CHECK(test, reldecl_read(core_str_from_cstr("reldecl 1\nend\n"), &decl, &why));
    CHECK_EQ_U64(test, decl.count, 0);
    for (reldecl_word word = RELDECL_CHANGE; word < RELDECL_WORDS; word++) CHECK(test, reldecl_next(&decl, word, NULL) == NULL);
    CHECK(test, reldecl_anys(&decl) == 0 && reldecl_times(&decl) == 4 && reldecl_person_no(&decl).len == 0);
    reldecl_kit_start(&written);
    CHECK(test, reldecl_write(&decl, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "reldecl 1\nend\n");
}

static void t_the_looks_go_through_the_rows(ctest_t *test) {
    CHECK(test, reads("new a\ntime 3x\nchange a b any\nnew c\nchange a d from +1 to +2\nchange a e any"));
    const reldecl_row *first = reldecl_next(&decl, RELDECL_NEW, NULL);
    CHECK(test, first == &decl.rows[0] && reldecl_next(&decl, RELDECL_NEW, first) == &decl.rows[3]);
    CHECK(test, reldecl_next(&decl, RELDECL_NEW, &decl.rows[3]) == NULL);
    CHECK_EQ_U64(test, reldecl_anys(&decl), 2);
    CHECK_EQ_U64(test, reldecl_times(&decl), 3);
}

static void t_a_range_the_wrong_way_round_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {FEE "from +0.55% to +0.40% of price", "+0.40%"},
        {FEE "from +2 to +1", "+1"},
        {FEE "from -1 to -2", "-2"},
    };
    REFUSE_ALL(test, rows, RELDECL_BACKWARDS);
    CHECK(test, reads(FEE "from -2 to -1") && decl.rows[0].low == -2 && decl.rows[0].high == -1);
    CHECK(test, decl.rows[0].range == RELDECL_RANGE_NUMBER);
    CHECK(test, reads(FEE "from +1 to +1"));
    CHECK(test, reads(FEE "from -9223372036854775807 to +9223372036854775807"));
    CHECK(test, decl.rows[0].low == -INT64_MAX && decl.rows[0].high == INT64_MAX);
}

static void t_a_number_in_another_form_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {FEE "from 40 to 55", "40"},
        {FEE "from +1 to 2", "2"},
        {FEE "from +1 to +2%", "+2%"},
        {FEE "from +1% to +2 of price", "+2"},
        {FEE "from +1.5 to +2", "+1.5"},
        {FEE "from +0.4% to +1% of price", "+0.4%"},
        {FEE "from +0.401% to +1% of price", "+0.401%"},
        {FEE "from + to +1", "+"},
        {FEE "from +% to +1% of price", "+%"},
        {FEE "from +01 to +1", "+01"},
        {FEE "from +01% to +1% of price", "+01%"},
        {FEE "from +1.% to +1% of price", "+1.%"},
        {FEE "from +1.x0% to +1% of price", "+1.x0%"},
        {FEE "from -9223372036854775808 to +1", "-9223372036854775808"},
        {FEE "from -10000.01% to +1% of price", "-10000.01%"},
        {FEE "from +.40% to +1% of price", "+.40%"},
        {FEE "where country=+1 from +1 to +2", "country=+1"},
        {FEE "where country=1% from +1 to +2", "country=1%"},
        {FEE "where country= from +1 to +2", "country="},
    };
    REFUSE_ALL(test, rows, RELDECL_BAD_NUMBER);
    CHECK(test, reads(FEE "from -10000% to +10000.00% of price"));
    CHECK(test, decl.rows[0].low == -RELDECL_PARTS_MOST && decl.rows[0].high == RELDECL_PARTS_MOST);
}

static void t_a_row_that_stops_early_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {"change fee.charged", ""}, {"change fee.charged fee", ""},       {FEE "from +1% to +2%", ""}, {FEE "where", ""},
        {FEE "where a=1", ""},      {FEE "from +1", ""},                  {FEE "from +1 to", ""},      {FEE "from +1% to +2% of", ""},
        {"time", ""},               {"person", ""},                       {"person no", ""},           {"says", ""},
        {"place", ""},              {"figure a share worse up", ""},      {"figure a share", ""},      {"figure a", ""},
        {"new", ""},                {"figure a share worse up alarm", ""}};
    REFUSE_ALL(test, rows, RELDECL_MISSING);
}

static void t_a_row_with_more_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {FEE "from +1 to +2 of price", "of price"},
        {FEE "any more", "more"},
        {"new fee.charged now", "now"},
        {"time 4x 5x", "5x"},
        {"figure a count worse up alarm 1 where b=1", "where b=1"},
    };
    REFUSE_ALL(test, rows, RELDECL_EXTRA);
}

static void t_an_unknown_word_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {"fee fee.charged", "fee"},
        {FEE "between +1 and +2", "between"},
        {FEE "from +1 and +2", "and"},
        {FEE "from +1% to +2% in price", "in"},
        {"person yes", "yes"},
        {"figure a sec worse up alarm 1", "sec"},
        {"figure a count better up alarm 1", "better"},
        {"figure a count worse high alarm 1", "high"},
        {"figure a count worse up above 1", "above"},
    };
    REFUSE_ALL(test, rows, RELDECL_UNKNOWN_WORD);
}

static void t_a_bad_name_is_refused(ctest_t *test) {
    static const refused_row rows[] = {
        {"new Fee", "Fee"},
        {"new fee..charged", "fee..charged"},
        {"new fee.", "fee."},
        {"new fee.7", "fee.7"},
        {"new .fee", ".fee"},
        {"place fee-list", "fee-list"},
        {"change fee.charged fee.sum any", "fee.sum"},
        {FEE "where country from +1 to +2", "country"},
        {FEE "where a.b=1 from +1 to +2", "a.b=1"},
        {FEE "where =1 from +1 to +2", "=1"},
        {FEE "from +1% to +2% of order.price", "order.price"},
    };
    REFUSE_ALL(test, rows, RELDECL_BAD_NAME);
    CHECK(test, reads("new a_7.b7"));
}

static void t_person_no_needs_a_reason(ctest_t *test) {
    refuses(test, "person no", RELDECL_MISSING, "");
    refuses(test, "person no  a", RELDECL_BAD_TEXT, " a");
    CHECK(test, reads("person no a"));
    CHECK(test, is(reldecl_person_no(&decl), "a"));
    CHECK(test, reldecl_read(core_str_from_cstr(RELDECL_FULL), &decl, &why));
    CHECK(test, is(reldecl_person_no(&decl), "the total is shared by all"));
}

static void t_a_time_goes_from_one_to_sixteen(ctest_t *test) {
    static const refused_row rows[] = {{"time 0x", "0x"}, {"time 17x", "17x"}, {"time 04x", "04x"},
                                       {"time 4", "4"},   {"time x", "x"},     {"time 4xx", "4xx"}};
    REFUSE_ALL(test, rows, RELDECL_BAD_NUMBER);
    CHECK(test, reads("time 1x") && reldecl_times(&decl) == 1);
    CHECK(test, reads("time 16x") && reldecl_times(&decl) == 16);
}

static void t_a_figure_needs_its_height(ctest_t *test) {
    static const refused_row rows[] = {
        {"figure a share worse up alarm 100.01%", "100.01%"},
        {"figure a share worse up alarm 2", "2"},
        {"figure a count worse up alarm 2%", "2%"},
        {"figure a ms worse up alarm 2%", "2%"},
        {"figure a ms worse up alarm +500", "+500"},
        {"figure a count worse up alarm -1", "-1"},
    };
    refuses(test, "figure payment.failed share worse up", RELDECL_MISSING, "");
    refuses(test, "figure payment.failed share worse up alarm", RELDECL_MISSING, "");
    REFUSE_ALL(test, rows, RELDECL_BAD_NUMBER);
    CHECK(test, reads("figure a share worse up alarm 100%") && decl.rows[0].alarm == RELDECL_WHOLE);
    CHECK(test, reads("figure a count worse down alarm 0") && decl.rows[0].worse == RELDECL_WORSE_DOWN);
    CHECK(test, decl.rows[0].unit == RELDECL_UNIT_COUNT && decl.rows[0].alarm == 0);
    CHECK(test, reads("figure a ms worse up alarm 20000") && decl.rows[0].unit == RELDECL_UNIT_MS && decl.rows[0].alarm == 20000);
}

CTEST_SUITE("reldecl_read",
            {"the_example_gives_these_rows", t_the_example_gives_these_rows},
            {"the_example_gives_these_values", t_the_example_gives_these_values},
            {"the_example_gives_this_figure", t_the_example_gives_this_figure},
            {"an_empty_declaration_allows_nothing", t_an_empty_declaration_allows_nothing},
            {"the_looks_go_through_the_rows", t_the_looks_go_through_the_rows},
            {"a_range_the_wrong_way_round_is_refused", t_a_range_the_wrong_way_round_is_refused},
            {"a_number_in_another_form_is_refused", t_a_number_in_another_form_is_refused},
            {"a_row_that_stops_early_is_refused", t_a_row_that_stops_early_is_refused},
            {"a_row_with_more_is_refused", t_a_row_with_more_is_refused},
            {"an_unknown_word_is_refused", t_an_unknown_word_is_refused},
            {"a_bad_name_is_refused", t_a_bad_name_is_refused},
            {"person_no_needs_a_reason", t_person_no_needs_a_reason},
            {"a_time_goes_from_one_to_sixteen", t_a_time_goes_from_one_to_sixteen},
            {"a_figure_needs_its_height", t_a_figure_needs_its_height})
