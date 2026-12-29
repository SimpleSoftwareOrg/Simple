#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_compute_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

typedef struct compute_case {
    const char *given;
    const char *said;
} compute_case;

static void compute_same(ctest_t *test, const char *said, const char *wanted) {
    if (wanted[0] == '\0') CHECK_EQ_STR(test, said, "");
    CHECK(test, screendoc_kit_holds(said, wanted));
}

static void t_facts_are_calculated_and_written_with_functions(ctest_t *test) {
    static const char *const good[] = {
        "{\"@call\":\"juiKnown\",\"args\":{\"otherwise\":\"not known\",\"value\":{\"@call\":\"formatMinorUnits\",\"catalogId\":"
        "\"io.github.simplesoftwareorg.jui.table.v1\",\"args\":{\"currency\":\"EUR\",\"value\":{\"@call\":\"juiSum\",\"args\":{\"values\":"
        "{\"@path\":\"lines\"},\"field\":\"cents\",\"where\":\"state\",\"is\":\"paid\"}}}}}}",
        "{\"@call\":\"formatMinorUnits\",\"catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"args\":{\"currency\":\"EUR\",\"value\":"
        "{\"@call\":\"juiSum\",\"args\":{\"values\":[{\"@path\":\"till_cents\"},{\"@path\":\"door_cents\"}]}}}}",
        "{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"open\":\"Still open\",\"paid\":\"Paid\"}}}",
        "{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"open\":\"Still open\"},\"otherwise\":\"Look at it\"}}",
        "{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@call\":\"juiEqual\",\"args\":{\"a\":{\"@path\":\"night_day\"},\"b\":{\"@path\":\"/page/today\"}}},"
        "\"then\":\"Tonight\",\"else\":{\"@call\":\"formatDate\",\"args\":{\"value\":{\"@path\":\"night_day\"},\"format\":\"d MMMM\"}},\"unknown\":\"\"}}",
        "{\"@call\":\"formatNumber\",\"args\":{\"value\":{\"@call\":\"juiCount\",\"args\":{\"values\":{\"@path\":\"/bill/rows\"},\"where\":\"late\"}}}}",
        "{\"@path\":\"ends_clock\"}",
        "{\"@path\":\"old_words\"}",
    };
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) CHECK_EQ_STR(test, screendoc_kit_compute_text(good[index]), "");
}

static void t_functions_stand_inside_a_text(ctest_t *test) {
    static const compute_case cases[] = {
        {"${title}: ${formatNumber(value: guest_count)} guests, ${ends_clock}", ""},
        {"${juiKnown(value: formatNumber(value: juiShare(part: door_cents, whole: juiAdd(a: till_cents, b: door_cents)), decimals: 0), otherwise: "
         "'a } b')} %",
         ""},
        {"${formatDate(value: /page/now, format: 'HH:mm')}", ""},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        compute_same(test, screendoc_kit_compute_inline(cases[index].given), cases[index].said);
    }
}

static void t_a_wrong_function_inside_a_text_is_told(ctest_t *test) {
    static const compute_case cases[] = {
        {"${guest_count}", "shows a bare number"},
        {"${formatNumber(value: juiCount(values: /bill/rows))}", "\"/bill/rows\" starts at the top. In a function between ${ and } it is not found"},
        {"${formatNumber(value: guest_count}", "the writing breaks off before"},
        {"${formatNumber(value guest_count)}", "the writing breaks off before"},
        {"${formatNumber(value: guest_count) x}", "the writing breaks off before"},
        {"${formatNumber(value: guest_count, value: guest_count)}", "\"formatNumber.value\" is there twice."},
        {"${juiKnown(value: title, otherwise: 'open)}", "between ${ and } stands a path or a function"},
        {"${juiChoose(if: or(values: [late, late]), then: 'Late', else: 'In time')}", "the writing breaks off before"},
        {"${now()}", "there is no function \"now\""},
        {"${formatNumber()}", "the function \"formatNumber\" needs value"},
        {"${formatNumber(count: 1)}", "\"formatNumber.count\" is not known. Possible: value, decimals, grouping."},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        compute_same(test, screendoc_kit_compute_inline(cases[index].given), cases[index].said);
    }
}

static void compute_all(ctest_t *test, const compute_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        compute_same(test, screendoc_kit_compute_inline(screendoc_kit_joined("${", cases[index].given, "}")), cases[index].said);
    }
}

static void t_what_does_not_belong_together_is_refused(ctest_t *test) {
    static const compute_case cases[] = {
        {"juiAdd(a: till_cents, b: guest_count)", "\"juiAdd\" takes money with money, or a number with a number."},
        {"juiAdd(a: till_cents, b: 500)", "\"juiAdd\" takes money with money"},
        {"juiAdd(a: till_cents, b: night_day)", "\"juiAdd.b\" is a day. It takes: a number, a written number, money."},
        {"juiAdd(a: till_cents, b: old_words)", "\"juiAdd.b\" is text."},
        {"juiMultiply(a: till_cents, b: door_cents)", "\"juiMultiply\" does not take money twice."},
        {"juiDivide(a: guest_count, b: till_cents)", "\"juiDivide\" divides money by a number or by money"},
        {"juiDivide(a: till_cents, b: guest_count, decimals: 1)", "\"juiDivide\" gives money in whole cents"},
        {"juiShare(part: till_cents, whole: guest_count)", "\"juiShare\" takes money of money"},
        {"juiShare(part: till_cents, whole: door_cents, decimals: 9)", "\"juiShare.decimals\" is a whole number from 0 to 6."},
        {"juiShare(part: till_cents, whole: door_cents, decimals: guest_count)", "\"juiShare.decimals\" is a number of the data."},
        {"juiEqual(a: till_cents, b: guest_count)", "two different things are compared."},
        {"juiEqual(a: title, b: 'Party')", "words are not compared."},
        {"juiEqual(a: state, b: 'gone')", "\"gone\" is no state of this column. It has: open, paid."},
        {"juiEqual(a: night_day, b: '26.12.')", "\"26.12.\" is compared with a value written like 0000-00-00"},
        {"juiLess(a: state, b: 'open')", "\"juiLess\" needs values with an order."},
    };
    compute_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_what_a_list_a_choice_and_the_page_do_not_take_is_refused(ctest_t *test) {
    static const compute_case cases[] = {
        {"juiSum(values: lines, field: 'name')", "\"juiSum\" takes money or numbers of the data"},
        {"juiSum(values: lines, field: 'price')", "the rows of this list have no \"price\". They have: name, cents, state, known."},
        {"juiSum(values: lines)", "\"juiSum\" needs \"field\""},
        {"juiCount(values: lines, where: 'state')", "\"juiCount\" needs \"is\""},
        {"juiCount(values: lines, where: 'state', is: 'late')", "\"late\" is no state of this column."},
        {"juiCount(values: lines, is: 'open')", "\"juiCount\" takes \"is\" only together with \"where\"."},
        {"juiChoose(if: late, then: till_cents, else: 'none')", "\"juiChoose\" gives the same kind of value"},
        {"juiChoose(if: late, then: till_cents, else: 0, unknown: 'none')", "\"juiChoose\" takes \"unknown\" only for words."},
        {"juiChoose(if: guest_count, then: 'a', else: 'b')", "\"juiChoose.if\" is a number of the data."},
        {"juiKnown(value: till_cents, otherwise: 0)", "\"juiKnown.value\" is money. It takes: text, a time of day."},
        {"not(value: late)", "\"not.value\" is a yes or no that can be not known. It takes: the function required."},
        {"juiAdd(a: till_cents, b: /page/today)", "\"juiAdd.b\" is a day."},
        {"juiAdd(a: till_cents, b: /page/host)", "the page has no \"/page/host\"."},
        {"title", ""},
    };
    compute_all(test, cases, sizeof cases / sizeof *cases);
}

static void t_a_bare_fact_is_never_shown(ctest_t *test) {
    static const compute_case cases[] = {
        {"{\"@path\":\"guest_count\"}", "shows a bare number of the data. Put the function formatNumber around it."},
        {"{\"@path\":\"till_cents\"}", "shows bare cents. Put the function formatMinorUnits around them."},
        {"{\"@path\":\"night_day\"}", "shows a bare day."},
        {"{\"@path\":\"opens_at\"}", "shows a bare day and time."},
        {"{\"@path\":\"state\"}", "shows a bare state. Give it words with the function juiPick."},
        {"{\"@path\":\"late\"}", "shows a bare yes or no."},
        {"{\"@path\":\"lines\"}", "is given a list, not a value."},
        {"{\"@path\":\"to\"}", "a link is not shown as text."},
        {"7", "must be text, {\"@path\":\"...\"} or a function"},
        {"{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"open\":\"Open\"}}}", "juiPick has no words for the state \"paid\"."},
        {"{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"gone\":\"Gone\"},\"otherwise\":\"\"}}",
         "\"gone\" in \"from\" is no state of this column."},
        {"{\"@call\":\"formatMinorUnits\",\"args\":{\"value\":{\"@path\":\"till_cents\"},\"currency\":\"EUR\"}}",
         "the function \"formatMinorUnits\" needs \"catalogId\": io.github.simplesoftwareorg.jui.table.v1"},
        {"{\"@call\":\"juiSum\",\"args\":{\"values\":[]}}", "\"juiSum.values\" is empty."},
        {"{\"@call\":\"formatNumber\",\"args\":{\"value\":{\"till\":1}}}", "must be text, {\"@path\":\"...\"} or a function"},
        {"{\"@call\":\"and\",\"args\":{\"values\":[{\"till\":1}]}}", "must be text, {\"@path\":\"...\"} or a function"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) compute_same(test, screendoc_kit_compute_text(cases[index].given), cases[index].said);
}

static void t_a_column_stands_there_by_a_yes_or_no(ctest_t *test) {
    static const compute_case cases[] = {
        {"{\"@call\":\"juiLess\",\"args\":{\"a\":{\"@path\":\"till_cents\"},\"b\":0}}", ""},
        {"{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"to\"}}}", ""},
        {"{\"@call\":\"not\",\"args\":{\"value\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"lines\"}}}}}", ""},
        {"{\"@call\":\"and\",\"args\":{\"values\":[{\"@path\":\"late\"},{\"@call\":\"juiAtLeast\",\"args\":{\"a\":{\"@path\":\"opens_at\"},\"b\":"
         "{\"@path\":\"/page/now\"}}}]}}",
         ""},
        {"{\"@path\":\"late\"}", ""},
        {"{\"@path\":\"title\"}", "part one, juiShown: needs a yes or no"},
        {"true", "part one, juiShown: is a yes or no of the data or of a function."},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        compute_same(test, screendoc_kit_compute_part("\"Column\",\"children\":[],\"juiShown\":", cases[index].given, ""), cases[index].said);
    }
}

static void t_a_tone_is_chosen_among_written_tones(ctest_t *test) {
    static const compute_case cases[] = {
        {"{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"state\"},\"from\":{\"open\":\"warning\",\"paid\":\"success\"}}}", ""},
        {"{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"late\"},\"then\":\"error\",\"else\":{\"@call\":\"juiPick\",\"args\":{\"value\":"
         "{\"@path\":\"state\"},\"from\":{\"open\":\"warning\"},\"otherwise\":\"quiet\"}}}}",
         ""},
        {"{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"late\"},\"then\":\"warning\",\"else\":\"\"}}", ""},
        {"\"\"", "is chosen by name in the screen, never taken from the data."},
        {"{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"late\"},\"then\":\"red\",\"else\":\"quiet\"}}", "part one, juiTone: is chosen by name"},
        {"{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"late\"},\"then\":{\"@path\":\"title\"},\"else\":\"quiet\"}}", "is chosen by name"},
        {"{\"@call\":\"juiKnown\",\"args\":{\"value\":\"error\",\"otherwise\":\"quiet\"}}", "is chosen by name"},
        {"{\"@path\":\"title\"}", "is chosen by name in the screen, never taken from the data."},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        compute_same(test, screendoc_kit_compute_part("\"Text\",\"text\":\"Bill\",\"juiTone\":", cases[index].given, ""), cases[index].said);
    }
}

static void t_a_calculation_marks_what_it_takes(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_compute_inline("${formatNumber(value: juiCount(values: lines, where: 'known'))}"), "");
    const screendoc_source *source = &screendoc_kit_read()->sources[0];
    CHECK(test, screendoc_shows_list(source, 0) && screendoc_shows_column(source, 14));
    CHECK(test, !screendoc_shows_column(source, 12) && !screendoc_shows_column(source, 1));
}

static void t_a_calculation_has_an_end(ctest_t *test) {
    const char *many = screendoc_kit_repeated("{\"@path\":\"till_cents\"},", 128);
    const char *sum = screendoc_kit_joined("{\"@call\":\"juiSum\",\"args\":{\"values\":[", many, "{\"@path\":\"till_cents\"}]}}");
    compute_same(test, screendoc_kit_compute_text(sum), "holds more than 128 values, paths and functions.");
}

CTEST_SUITE("screendoc_compute", {"facts_are_calculated_and_written_with_functions", t_facts_are_calculated_and_written_with_functions},
            {"functions_stand_inside_a_text", t_functions_stand_inside_a_text},
            {"a_wrong_function_inside_a_text_is_told", t_a_wrong_function_inside_a_text_is_told},
            {"what_does_not_belong_together_is_refused", t_what_does_not_belong_together_is_refused},
            {"what_a_list_a_choice_and_the_page_do_not_take_is_refused", t_what_a_list_a_choice_and_the_page_do_not_take_is_refused},
            {"a_bare_fact_is_never_shown", t_a_bare_fact_is_never_shown},
            {"a_column_stands_there_by_a_yes_or_no", t_a_column_stands_there_by_a_yes_or_no},
            {"a_tone_is_chosen_among_written_tones", t_a_tone_is_chosen_among_written_tones},
            {"a_calculation_marks_what_it_takes", t_a_calculation_marks_what_it_takes},
            {"a_calculation_has_an_end", t_a_calculation_has_an_end})
