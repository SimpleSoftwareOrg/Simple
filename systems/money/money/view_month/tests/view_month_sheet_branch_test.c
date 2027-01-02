#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { BRANCH_FIRST = 20819, BRANCH_JAN1 = 20819 };

static void branch_test_one_night(costs_month *month, int32_t day) {
    month->n_nights = 1;
    month->night[0] = (costs_month_night){.final = true, .day = day, .took_place = true, .income_state = COSTS_NIGHT_SALES_KNOWN,
                                          .left_known = true};
}

static const char *branch_test_goods(costs_month_goods goods) {
    view_month_test_reset(BRANCH_FIRST);
    costs_month *month = view_month_test_month();
    month->n_with_income = 1;
    month->goods = goods;
    return view_month_test_written(BRANCH_FIRST);
}

static void t_all_goods_counted_and_priced_are_whole(ctest_t *test) {
    const char *json = branch_test_goods((costs_month_goods){.net_cents = 900, .units_sold = 52, .units_covered = 52, .known = true});
    CHECK(test, view_month_test_says(json, "\"goods_cents\":900,\"goods_whole\":true,\"sold_count\":52,\"covered_count\":52,"));
    CHECK(test, view_month_test_says(json, "\"whole\":true,"));
    CHECK(test, view_month_test_says(branch_test_goods((costs_month_goods){.known = true}), "\"goods_cents\":0,\"goods_whole\":true,\"sold_count\":0,"));
}

static void t_a_part_of_the_goods_is_not_whole(ctest_t *test) {
    const char *json = branch_test_goods((costs_month_goods){.net_cents = 900, .units_sold = 52, .units_covered = 38, .known = true});
    CHECK(test, view_month_test_says(json, "\"goods_cents\":900,\"goods_whole\":false,\"sold_count\":52,\"covered_count\":38,"));
    CHECK(test, view_month_test_says(json, "\"whole\":false,"));
    json = branch_test_goods((costs_month_goods){.net_cents = 900, .units_sold = 5, .units_covered = 5, .nights_without = 2, .known = true});
    CHECK(test, view_month_test_says(json, "\"goods_whole\":false,"));
}

static void t_goods_not_known_have_no_amount(ctest_t *test) {
    const char *json = branch_test_goods((costs_month_goods){.units_sold = 7, .products_without_recipe = 1});
    CHECK(test, view_month_test_says(json, "\"goods_whole\":false,\"sold_count\":7,\"covered_count\":0,\"no_price_count\":0,\"no_recipe_count\":1,"));
    CHECK(test, view_month_test_says(json, "\"goods_cents\":null"));
}

static void t_the_month_after_is_there_when_this_one_is_over(ctest_t *test) {
    view_month_test_reset(BRANCH_FIRST);
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "{\"id\":\"after\",\"side\":\"after\",\"month_day\":\"2027-02-01\","
                                                                           "\"to_month\":\"money_month:2027-02\"}]"));
    view_month_test_month()->open = true;
    CHECK(test, !view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"after\""));
}

static void t_two_and_three_events_on_a_day(ctest_t *test) {
    view_month_test_reset(BRANCH_FIRST);
    branch_test_one_night(view_month_test_month(), BRANCH_JAN1);
    view_month_test_event(1, BRANCH_JAN1, "Alpha");
    view_month_test_event(2, BRANCH_JAN1, "Beta");
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"events_count\":2,\"event\":\"Alpha\",\"second_event\":\"Beta\","));
    view_month_test_event(3, BRANCH_JAN1, "Gamma");
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"events_count\":3,\"event\":\"Alpha\",\"second_event\":\"Beta\","));
    view_month_test_event_cancel(2);
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"events_count\":2,\"event\":\"Alpha\",\"second_event\":\"Gamma\","));
}

static void t_a_day_without_a_night(ctest_t *test) {
    view_month_test_reset(BRANCH_FIRST);
    costs_month *month = view_month_test_month();
    branch_test_one_night(month, BRANCH_JAN1);
    view_month_test_event(1, BRANCH_JAN1, "Alpha");
    month->night[0].took_place = false;
    month->night[0].income_state = COSTS_NIGHT_SALES_ABSENT;
    month->night[0].left_known = false;
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST),
                                     "\"night_day\":\"2027-01-01\",\"final\":true,\"cost_cents\":0,\"costs\":\"open\","));
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"nights_count\":0,"));
    CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), "\"gross_cents\":null,\"net_cents\":null}"));
}

static void t_an_only_the_till_day_has_no_costs_and_no_night_count(ctest_t *test) {
    view_month_test_reset(BRANCH_FIRST);
    costs_month *month = view_month_test_month();
    month->n_nights = 1;
    month->night[0] = (costs_month_night){.final = true, .day = BRANCH_JAN1, .only_till = true,
                                          .gross_cents = 1600, .net_cents = 1600,
                                          .income_state = COSTS_NIGHT_SALES_KNOWN, .left_known = true};
    month->tip_cents = 200;
    month->n_tips_unknown = 1;
    const char *json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "\"nights_count\":0,\"income_nights_count\":0,"));
    CHECK(test, view_month_test_says(json, "\"tips_cents\":200,"));
    CHECK(test, view_month_test_says(json, "\"costs\":\"till\",\"only_till\":true,\"events_count\":null,\"event\":null,"
                                           "\"second_event\":null,\"cost_cents\":null}"));
}

static void t_the_costs_of_a_night_have_one_state(ctest_t *test) {
    static const struct {
        costs_month_night night;
        const char *said;
    } cases[] = {
        {{.left_known = true}, "\"cost_cents\":0,\"costs\":\"none\","},
        {{.left_known = true, .cost_cents = 700}, "\"cost_cents\":700,\"costs\":\"known\","},
        {{.left_known = true, .cost_cents = 700, .estimated = true}, "\"cost_cents\":700,\"costs\":\"about\","},
        {{.left_known = true, .estimated = true}, "\"cost_cents\":0,\"costs\":\"about\","},
        {{.cost_cents = 700, .missing = 2, .estimated = true}, "\"cost_cents\":700,\"costs\":\"part\","},
        {{.cost_cents = 700}, "\"cost_cents\":700,\"costs\":\"open\","},
        {{.missing = 2}, "\"cost_cents\":0,\"costs\":\"open\","},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        view_month_test_reset(BRANCH_FIRST);
        costs_month *month = view_month_test_month();
        month->night[0] = cases[index].night;
        month->night[0].day = BRANCH_JAN1;
        month->n_nights = 1;
        CHECK(test, view_month_test_says(view_month_test_written(BRANCH_FIRST), cases[index].said));
    }
}

static void t_a_line_outside_the_book_has_no_name(ctest_t *test) {
    view_month_test_reset(BRANCH_FIRST);
    costs_month *month = view_month_test_month();
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    month->row[0] = (costs_night_row){.line = 9, .cents = 100, .known = true, .from = COSTS_FROM_ENTRY};
    month->n_rows = 1;
    month->below[0] = (costs_month_below){.line = 10, .cents = 200, .known = true, .estimated = true};
    month->n_below = 1;
    const char *json = view_month_test_written(BRANCH_FIRST);
    CHECK(test, view_month_test_says(json, "{\"result\":\"cost\",\"estimated\":false,\"source\":\"entry\",\"cents\":100,\"name\":null}"));
    CHECK(test, view_month_test_says(json, "\"below\":[{\"cents\":200,\"estimated\":true,\"name\":null}]"));
}

static void branch_test_cap_month(costs_month *month) {
    uint32_t index = 0;
    (void)view_month_test_line("Rent", MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    while (index < 31) {
        month->night[index].day = BRANCH_JAN1 + (int32_t)index;
        month->night[index].took_place = true;
        month->night[index].final = true;
        index++;
    }
    index = 0;
    while (index < 48) {
        month->row[index] = (costs_night_row){.line = 1, .cents = 100, .known = true};
        month->below[index] = (costs_month_below){.line = 1, .cents = 100, .known = true};
        index++;
    }
}

static void t_counts_above_their_caps_are_cut(ctest_t *test) {
    costs_month *month;
    bool accepted = false;
    uint32_t edge = 0;
    uint32_t over = 0;
    view_month_test_reset(BRANCH_FIRST);
    month = view_month_test_month();
    branch_test_cap_month(month);
    month->n_nights = 31;
    month->n_rows = 48;
    month->n_below = 48;
    edge = view_month_test_collect(BRANCH_FIRST, &accepted);
    CHECK(test, accepted);
    CHECK(test, edge > 0 && edge <= 65488);
    month->n_nights = 32;
    month->n_rows = 49;
    month->n_below = 49;
    over = view_month_test_collect(BRANCH_FIRST, &accepted);
    CHECK(test, accepted);
    CHECK_EQ_U64(test, over, edge);
}

CTEST_SUITE("view_month_sheet_branch",
            {"all_goods_counted_and_priced_are_whole", t_all_goods_counted_and_priced_are_whole},
            {"a_part_of_the_goods_is_not_whole", t_a_part_of_the_goods_is_not_whole},
            {"goods_not_known_have_no_amount", t_goods_not_known_have_no_amount},
            {"the_costs_of_a_night_have_one_state", t_the_costs_of_a_night_have_one_state},
            {"the_month_after_is_there_when_this_one_is_over", t_the_month_after_is_there_when_this_one_is_over},
            {"two_and_three_events_on_a_day", t_two_and_three_events_on_a_day},
            {"a_day_without_a_night", t_a_day_without_a_night},
            {"an_only_the_till_day_has_no_costs_and_no_night_count", t_an_only_the_till_day_has_no_costs_and_no_night_count},
            {"a_line_outside_the_book_has_no_name", t_a_line_outside_the_book_has_no_name},
            {"counts_above_their_caps_are_cut", t_counts_above_their_caps_are_cut})
