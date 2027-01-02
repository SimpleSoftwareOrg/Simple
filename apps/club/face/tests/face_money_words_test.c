#include <stdio.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"

enum { WORDS_DATA_BYTES = 4096, WORDS_SAID_BYTES = 1024 };

typedef struct words_case {
    const char *night;
    const char *said;
} words_case;

typedef struct words_sheet {
    const char *block;
    const char *source;
    const words_case *cases;
    size_t count;
} words_sheet;

static char words_data[WORDS_DATA_BYTES];

static bool words_take(core_str_t *left, const char *sign) {
    core_str_t wanted = core_str_from_cstr(sign);
    if (!core_str_starts_with(*left, wanted)) return false;
    *left = (core_str_t){left->ptr + wanted.len, left->len - wanted.len};
    return true;
}

static const char *words_typed(const char *said) {
    static char typed[WORDS_SAID_BYTES];
    core_str_t left = core_str_from_cstr(said);
    core_buf_t out;
    core_buf_start(&out, typed, sizeof typed);
    while (left.len > 0) {
        if (words_take(&left, "\xC2\xA0\xE2\x82\xAC")) {
            core_buf_put_str(&out, core_str_from_cstr(" EUR"));
        } else if (words_take(&left, "\xE2\x88\x92")) {
            core_buf_put_char(&out, '-');
        } else {
            core_buf_put_char(&out, left.ptr[0]);
            left = (core_str_t){left.ptr + 1, left.len - 1u};
        }
    }
    return core_buf_overflow(&out) ? "too many words" : core_buf_cstr(&out);
}

static const char words_likes[] =
    "\"likes\":{\"costs\":{\"final\":true,\"income\":\"known\",\"gross_cents\":120000,\"net_cents\":100000,\"bar_vat_known\":true,"
    "\"door_vat_known\":true,\"other_vat_known\":true,\"beyond\":false,\"known\":true,\"lines\":[{\"like\":\"line\"},{\"like\":\"artist\"}],"
    "\"below\":[],\"loose\":[],\"more\":[],\"more_below\":[],\"gaps\":[],\"unknown_count\":0,\"estimated_count\":0,"
    "\"costs_cents\":35000},\"line\":{\"name\":\"Cleaning\",\"cents\":5000,\"known\":true,\"estimated\":false,\"how\":\"night\","
    "\"source\":\"rate\",\"why\":null,\"number_quarters\":null,\"left_out\":false,\"pay_differs\":false,\"only_till\":false},"
    "\"artist\":{\"name\":\"DJ\",\"cents\":30000,\"known\":true,\"estimated\":false,\"how\":\"night\",\"source\":\"bill\",\"why\":null,"
    "\"number_quarters\":null,\"left_out\":false,\"pay_differs\":false,\"only_till\":false},"
    "\"unsaid\":{\"name\":\"Bar staff\",\"cents\":2000,\"known\":false,\"estimated\":false,\"how\":\"person\",\"source\":null,\"why\":\"entry\","
    "\"number_quarters\":null,\"left_out\":false,\"pay_differs\":false,\"only_till\":false},"
    "\"gap\":{\"name\":\"Bar staff\",\"how\":\"person\",\"why\":\"entry\"},\"tape\":{\"name\":\"Tape\",\"cents\":1000,\"known\":true,"
    "\"estimated\":false},\"beside\":{\"name\":\"Tape\",\"cents\":1000,\"known\":true,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
    "\"money\":{\"source\":\"receipts\",\"final\":true,\"begun\":true,\"over\":true,\"end_day\":\"2027-01-17\",\"bar_cents\":290500,"
    "\"door_cents\":140550,\"other_cents\":0,\"cash_cents\":142250,\"card_cents\":310000,\"other_paid_cents\":0,\"till_tip_cents\":21200,"
    "\"terminal_tip_cents\":4800,\"terminal_final\":true,\"open_count\":0,\"open_paid_cents\":0,\"refused_count\":0,\"costs_here\":false,"
    "\"to_costs\":null,\"to_sold\":null}}";

static const char *words_put(words_sheet sheet, size_t index) {
    int bytes = snprintf(words_data, sizeof words_data, "{%s,\"%s\":{\"none\":[],\"rows\":[{\"like\":\"%s\"%s}]}}", words_likes, sheet.source,
                         sheet.source, sheet.cases[index].night);
    return bytes > 0 && (size_t)bytes < sizeof words_data ? words_data : "";
}

static void words_check(ctest_t *test, words_sheet sheet) {
    const screenfile_block *block = face_day_kit_read(sheet.block, SCREENFILE_WIDE);
    for (size_t index = 0; index < sheet.count; index++) {
        const char *said = block == NULL ? "no block" : say_kit_said(block->drawn.document, words_put(sheet, index));
        CHECK_EQ_STR(test, words_typed(said), sheet.cases[index].said);
    }
}

static const words_case words_left[] = {
    {"", "650.00 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|"
     "without VAT|-350.00 EUR|Left|650.00 EUR|Rent, goods and the other costs of the month are not taken off here."},
    {",\"final\":false",
     "650.00 EUR|is left of this night so far.|Came in so far, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-350.00 EUR|Left|"
     "650.00 EUR|Rent, goods and the other costs of the month are not taken off here."},
    {",\"estimated_count\":1,\"lines\":[{\"like\":\"line\"},{\"like\":\"line\",\"cents\":30000,\"estimated\":true}]",
     "about 650.00 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs, about|without VAT|-350.00 EUR|"
     "Left, about|650.00 EUR|Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":130050,\"lines\":[{\"like\":\"line\",\"cents\":130050}]",
     "-300.50 EUR|is the loss of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-1,300.50 EUR|Left|"
     "-300.50 EUR|Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":100000,\"lines\":[{\"like\":\"line\",\"cents\":100000}]",
     "0.00 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-1,000.00 EUR|Left|0.00 EUR|"
     "Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":0,\"lines\":[]",
     "1,000.00 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|0.00 EUR|Left|1,000.00 EUR|"
     "Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":25001,\"lines\":[{\"like\":\"artist\"},{\"like\":\"line\",\"cents\":-4999,\"source\":\"entry\"}]",
     "749.99 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-250.01 EUR|Left|749.99 EUR|"
     "Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":35999",
     "640.01 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-359.99 EUR|Left|640.01 EUR|"
     "Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":36000,\"estimated_count\":1",
     "about 640.00 EUR|is left of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs, about|without VAT|-360.00 EUR|"
     "Left, about|640.00 EUR|Rent, goods and the other costs of the month are not taken off here."},
    {",\"costs_cents\":100001",
     "-0.01 EUR|is the loss of this night.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs|without VAT|-1,000.01 EUR|Left|-0.01 EUR|"
     "Rent, goods and the other costs of the month are not taken off here."},
};

static const words_case words_not_known[] = {
    {",\"costs_cents\":7000,\"known\":false,\"unknown_count\":1,\"gaps\":[{\"like\":\"gap\"}],\"lines\":[{\"like\":\"line\"},{\"like\":\"unsaid\"}]",
     "What is left is not known yet.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs known so far|1 is missing|-70.00 EUR|"
     "1 cost is missing|Bar staff|nobody has said how many|not known"},
    {",\"known\":false,\"loose\":[{\"name\":null,\"persons_count\":2},{\"name\":\"Helpers\",\"persons_count\":1}]",
     "What is left is not known yet.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs known so far|2 are missing|-350.00 EUR|"
     "2 costs are missing|A position without a name: 2 people|no cost line names this position|Helpers: 1 person|no cost line names this position"},
    {",\"costs_cents\":2000,\"known\":false,\"unknown_count\":1,\"gaps\":[{\"like\":\"gap\"}],\"lines\":[{\"like\":\"unsaid\"}],"
     "\"loose\":[{\"name\":\"Helpers\",\"persons_count\":3}]",
     "What is left is not known yet.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs known so far|2 are missing|-20.00 EUR|"
     "2 costs are missing|Bar staff|nobody has said how many|not known|Helpers: 3 people|no cost line names this position"},
    {",\"costs_cents\":36000,\"known\":false,\"unknown_count\":3,\"gaps\":[{\"like\":\"gap\"}]",
     "What is left is not known yet.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs known so far|3 are missing|-360.00 EUR|"
     "3 costs are missing|Bar staff|nobody has said how many|not known|And 2 more, named under the costs of this night"},
    {",\"known\":false,\"income\":\"none\",\"final\":false,\"gross_cents\":null,\"net_cents\":null",
     "What is left is not known yet.|Costs|without VAT|-350.00 EUR|Something is missing|No income is known for this night"},
    {",\"known\":false,\"net_cents\":null,\"bar_vat_known\":false",
     "What is left is not known yet.|Came in, with VAT|the VAT is not entered|1,200.00 EUR|Costs|without VAT|-350.00 EUR|Something is missing|"
     "The VAT of the bar is not entered"},
    {",\"known\":false,\"beyond\":true",
     "What is left is not known yet.|Came in, without VAT|1,200.00 EUR with VAT|1,000.00 EUR|Costs known so far|not all are known|-350.00 EUR|"
     "Something is missing|More than can be counted on one night"},
};

static void t_what_is_left_is_the_income_less_every_cost(ctest_t *test) {
    words_check(test, (words_sheet){"night_left", "costs", words_left, sizeof words_left / sizeof words_left[0]});
}

static const words_case words_colours[] = {
    {"", "success:650.00 EUR|quiet:is left"},
    {",\"costs_cents\":99999", "success:0.01 EUR|quiet:is left"},
    {",\"costs_cents\":100000", "0.00 EUR|quiet:is left"},
    {",\"costs_cents\":110000", "-100.00 EUR|quiet:is the loss"},
};

static void t_only_a_gain_is_green(ctest_t *test) {
    const words_sheet sheet = {"night_left", "costs", words_colours, sizeof words_colours / sizeof words_colours[0]};
    const screenfile_block *block = face_day_kit_read(sheet.block, SCREENFILE_WIDE);
    for (size_t index = 0; index < sheet.count; index++) {
        const char *said = words_typed(block == NULL ? "no block" : say_kit_toned(block->drawn.document, words_put(sheet, index)));
        CHECK_EQ_STR(test, core_str_starts_with(core_str_from_cstr(said), core_str_from_cstr(sheet.cases[index].said)) ? sheet.cases[index].said : said,
                     sheet.cases[index].said);
    }
}

static void t_nothing_is_left_while_a_part_is_not_known(ctest_t *test) {
    words_check(test, (words_sheet){"night_left", "costs", words_not_known, sizeof words_not_known / sizeof words_not_known[0]});
}

static const words_case words_costs[] = {
    {"", "Cleaning|rate for each night|50.00 EUR|DJ|by bill|300.00 EUR|Together|350.00 EUR"},
    {",\"costs_cents\":0,\"lines\":[]", "Together|0.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"},{\"like\":\"line\",\"name\":\"Guard\",\"cents\":0,\"source\":\"free\"}]",
     "Cleaning|rate for each night|50.00 EUR|Guard|costs nothing by its rate|0.00 EUR|Together|50.00 EUR"},
    {",\"costs_cents\":17500,\"lines\":[{\"like\":\"line\"},{\"like\":\"line\",\"name\":\"Bar staff\",\"cents\":12500,\"how\":\"person\",\"source\":\"shifts\","
     "\"number_quarters\":10}]",
     "Cleaning|rate for each night|50.00 EUR|Bar staff|2.5 people, from the shift list|125.00 EUR|Together|175.00 EUR"},
    {",\"costs_cents\":8333,\"estimated_count\":1,\"lines\":[{\"like\":\"line\"},{\"like\":\"line\",\"name\":\"Host\",\"cents\":3333,"
     "\"how\":\"hour\",\"source\":\"usual\",\"number_quarters\":4,\"estimated\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Host|estimate: 1 hour, as usual|33.33 EUR|Together, about|83.33 EUR"},
    {",\"costs_cents\":28500,\"lines\":[{\"like\":\"artist\"},{\"like\":\"line\",\"cents\":-1500,\"source\":\"entry\",\"left_out\":true,\"pay_differs\":true}]",
     "DJ|by bill|300.00 EUR|Cleaning|entered by an owner, an estimate for a cancelled event is left out, the pay at the shift is another; the rate "
     "counts|-15.00 EUR|Together|285.00 EUR"},
    {",\"costs_cents\":0,\"lines\":[{\"like\":\"line\",\"cents\":0,\"source\":\"only_till\",\"left_out\":true,\"only_till\":true}]",
     "Cleaning|Only the till, left out|0.00 EUR|Together|0.00 EUR"},
    {",\"costs_cents\":750,\"lines\":[{\"like\":\"line\",\"cents\":750,\"source\":\"entry\",\"left_out\":true,\"only_till\":true}]",
     "Cleaning|entered by an owner, Only the till: estimate left out|7.50 EUR|Together|7.50 EUR"},
    {",\"costs_cents\":7000,\"known\":false,\"unknown_count\":1,\"lines\":[{\"like\":\"line\"},{\"like\":\"unsaid\"}]",
     "Cleaning|rate for each night|50.00 EUR|Bar staff|not all of it is known|20.00 EUR|Known so far|70.00 EUR"},
    {",\"costs_cents\":5000,\"known\":false,\"unknown_count\":1,\"lines\":[{\"like\":\"line\"}],\"gaps\":[{\"like\":\"gap\"}]",
     "Cleaning|rate for each night|50.00 EUR|Known so far|50.00 EUR"},
    {",\"known\":false,\"loose\":[{\"name\":\"Helpers\",\"persons_count\":1}]",
     "Cleaning|rate for each night|50.00 EUR|DJ|by bill|300.00 EUR|Known so far|350.00 EUR"},
};

static const words_case words_more[] = {
    {",\"costs_cents\":36000,\"more\":[{\"like\":\"tape\"},{\"like\":\"tape\",\"name\":\"Ice\",\"cents\":0}]",
     "Cleaning|rate for each night|50.00 EUR|DJ|by bill|300.00 EUR|Tape: 10.00 EUR|Ice: 0.00 EUR|Together|360.00 EUR"},
    {",\"costs_cents\":6000,\"estimated_count\":1,\"lines\":[{\"like\":\"line\"}],\"more\":[{\"like\":\"tape\",\"estimated\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Tape: 10.00 EUR, an estimate|Together, about|60.00 EUR"},
    {",\"costs_cents\":6000,\"known\":false,\"unknown_count\":2,\"lines\":[{\"like\":\"line\"}],\"more\":[{\"like\":\"tape\",\"known\":false},"
     "{\"like\":\"tape\",\"name\":\"Ice\",\"cents\":0,\"known\":false}]",
     "Cleaning|rate for each night|50.00 EUR|Tape: 10.00 EUR, not all of it is known|Ice: not known|Known so far|60.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"more_below\":["
     "{\"name\":\"Paint\",\"cents\":99900,\"known\":true,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
     "{\"name\":\"Lamp\",\"cents\":500,\"known\":false,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
     "{\"name\":\"Sofa\",\"cents\":0,\"known\":false,\"estimated\":false,\"left_out\":false,\"only_till\":false}]",
     "Cleaning|rate for each night|50.00 EUR|Paint: 999.00 EUR, not in the result|Lamp: 5.00 EUR, not all of it is known, not in the result|"
     "Sofa: not known, not in the result|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"more_below\":[{\"like\":\"beside\",\"estimated\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"known\":false,\"estimated\":true},{\"like\":\"beside\",\"name\":\"Sofa\"}]",
     "Cleaning|rate for each night|50.00 EUR|Tape: 10.00 EUR, an estimate, not in the result|"
     "Lamp: 10.00 EUR, not all of it is known, an estimate, not in the result|Sofa: 10.00 EUR, not in the result|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"more_below\":[{\"like\":\"beside\",\"cents\":0,\"left_out\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"estimated\":true,\"left_out\":true},"
     "{\"like\":\"beside\",\"name\":\"Sofa\",\"known\":false,\"left_out\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Tape: 0.00 EUR, not in the result, left out: nothing took place that day|"
     "Lamp: 10.00 EUR, an estimate, not in the result, an estimate for a cancelled event is left out|"
     "Sofa: 10.00 EUR, not all of it is known, not in the result|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"more_below\":[{\"like\":\"beside\",\"cents\":0,\"left_out\":true,\"only_till\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"estimated\":true,\"left_out\":true,\"only_till\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Tape: 0.00 EUR, not in the result, Only the till, left out|"
     "Lamp: 10.00 EUR, an estimate, not in the result, Only the till: estimate left out|Together|50.00 EUR"},
};

static const words_case words_below[] = {
    {",\"costs_cents\":5000,\"below\":[{\"name\":\"Paint\",\"cents\":99900,\"known\":true,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
     "{\"name\":\"Lamp\",\"cents\":500,\"known\":false,\"estimated\":false,\"left_out\":false,\"only_till\":false},"
     "{\"name\":\"Sofa\",\"cents\":0,\"known\":false,\"estimated\":false,\"left_out\":false,\"only_till\":false}],\"lines\":[{\"like\":\"line\"}]",
     "Cleaning|rate for each night|50.00 EUR|Paint|not in the result|999.00 EUR|Lamp|not in the result, not all of it is known|5.00 EUR|Sofa|"
     "not in the result|not known|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"below\":[{\"like\":\"beside\",\"estimated\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"known\":false,\"estimated\":true},{\"like\":\"beside\",\"name\":\"Sofa\"}]",
     "Cleaning|rate for each night|50.00 EUR|Tape|not in the result, an estimate|10.00 EUR|Lamp|not in the result, not all of it is known|"
     "10.00 EUR|Sofa|not in the result|10.00 EUR|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"below\":[{\"like\":\"beside\",\"cents\":0,\"left_out\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"estimated\":true,\"left_out\":true},"
     "{\"like\":\"beside\",\"name\":\"Sofa\",\"known\":false,\"left_out\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Tape|not in the result, left out: nothing took place that day|0.00 EUR|"
     "Lamp|not in the result, an estimate, an estimate for a cancelled event is left out|10.00 EUR|"
     "Sofa|not in the result, not all of it is known|10.00 EUR|Together|50.00 EUR"},
    {",\"costs_cents\":5000,\"lines\":[{\"like\":\"line\"}],\"below\":[{\"like\":\"beside\",\"cents\":0,\"left_out\":true,\"only_till\":true},"
     "{\"like\":\"beside\",\"name\":\"Lamp\",\"estimated\":true,\"left_out\":true,\"only_till\":true}]",
     "Cleaning|rate for each night|50.00 EUR|Tape|not in the result, Only the till, left out|0.00 EUR|"
     "Lamp|not in the result, an estimate, Only the till: estimate left out|10.00 EUR|Together|50.00 EUR"},
};

static void t_the_costs_and_their_total(ctest_t *test) {
    words_check(test, (words_sheet){"night_costs", "costs", words_costs, sizeof words_costs / sizeof words_costs[0]});
}

static void t_the_short_lines_say_what_they_know(ctest_t *test) {
    words_check(test, (words_sheet){"night_costs", "costs", words_more, sizeof words_more / sizeof words_more[0]});
}

static void t_what_is_not_in_the_result_is_not_in_the_sum(ctest_t *test) {
    words_check(test, (words_sheet){"night_costs", "costs", words_below, sizeof words_below / sizeof words_below[0]});
}

static const words_case words_tips[] = {
    {"", "At the till|212.00 EUR|On the card terminal|48.00 EUR|Not in the income."},
    {",\"till_tip_cents\":0,\"terminal_tip_cents\":0", "At the till|0.00 EUR|On the card terminal|0.00 EUR|Not in the income."},
    {",\"final\":false,\"terminal_final\":false", "At the till so far|212.00 EUR|On the card terminal so far|48.00 EUR|Not in the income."},
    {",\"terminal_tip_cents\":null,\"terminal_final\":null",
     "At the till|212.00 EUR|Not in the income.|Tips on the card terminal are not known for this night."},
    {",\"source\":\"totals\",\"till_tip_cents\":null",
     "On the card terminal|48.00 EUR|Not in the income.|Tips at the till are not known for this night."},
    {",\"source\":\"totals\",\"till_tip_cents\":null,\"terminal_tip_cents\":null", "Tips at the till are not known for this night."},
};

static void t_tips_of_the_till_and_of_the_terminal_stand_apart(ctest_t *test) {
    words_check(test, (words_sheet){"night_tips", "money", words_tips, sizeof words_tips / sizeof words_tips[0]});
}

static const words_case words_money[] = {
    {"", "4,310.50 EUR|Income, VAT included. All receipts are in.|Bar|2,905.00 EUR|Door|1,405.50 EUR|Paid in "
    "cash 1,422.50 EUR, by card 3,100.00 EUR, tips at the till included|Tips at the till|212.00 EUR|Tips on the card terminal|48.00 EUR|"
    "For the staff, not in the income."},
    {",\"other_cents\":-50000",
     "3,810.50 EUR|Income, VAT included. All receipts are in.|Bar|2,905.00 EUR|Door|1,405.50 EUR|Other tills|-500.00 EUR|"
     "Paid in cash 1,422.50 EUR, by card 3,100.00 EUR, tips at the till included|Tips at the till|212.00 EUR|Tips on the card terminal|48.00 EUR|"
     "For the staff, not in the income."},
    {",\"bar_cents\":-7,\"door_cents\":0,\"source\":\"totals\",\"till_tip_cents\":null,\"terminal_tip_cents\":null",
     "-0.07 EUR|Income, VAT included. Only bar and door are known for this night.|Bar|-0.07 EUR|Door|0.00 EUR|"
     "Tips at the till are not known for this night."},
    {",\"final\":false,\"costs_here\":true",
     "Bar|2,905.00 EUR|Door|1,405.50 EUR|Came in, VAT included|4,310.50 EUR|"
     "Paid in cash 1,422.50 EUR, by card 3,100.00 EUR, tips at the till included|So far: more can come in."},
    {",\"source\":null,\"bar_cents\":null,\"door_cents\":null,\"other_cents\":null,\"cash_cents\":null,\"card_cents\":null,"
     "\"other_paid_cents\":null,\"till_tip_cents\":null,\"terminal_tip_cents\":null",
     "No income is known for this night."},
};

static void t_the_income_is_the_bar_the_door_and_the_other_tills(ctest_t *test) {
    words_check(test, (words_sheet){"night_money", "money", words_money, sizeof words_money / sizeof words_money[0]});
}

CTEST_SUITE("face_money_words",
            {"what_is_left_is_the_income_less_every_cost", t_what_is_left_is_the_income_less_every_cost},
            {"only_a_gain_is_green", t_only_a_gain_is_green},
            {"nothing_is_left_while_a_part_is_not_known", t_nothing_is_left_while_a_part_is_not_known},
            {"the_costs_and_their_total", t_the_costs_and_their_total},
            {"the_short_lines_say_what_they_know", t_the_short_lines_say_what_they_know},
            {"what_is_not_in_the_result_is_not_in_the_sum", t_what_is_not_in_the_result_is_not_in_the_sum},
            {"tips_of_the_till_and_of_the_terminal_stand_apart", t_tips_of_the_till_and_of_the_terminal_stand_apart},
            {"the_income_is_the_bar_the_door_and_the_other_tills", t_the_income_is_the_bar_the_door_and_the_other_tills})
