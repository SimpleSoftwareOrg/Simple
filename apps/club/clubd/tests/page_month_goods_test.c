#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { GOODS_BYTES = 2048, GOODS_ANSWER_BYTES = 8192, GOODS_LATE_MS = 7200000, GOODS_RECEIPTS = 2, GOODS_FIRST = 501 };

static const char goods_registers[] = "PAGE_BLOCKS=on\nICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2\nICASH_CASH_PAY_TYPES=1\n"
                                      "ICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n";
static const char *const goods_sold[GOODS_RECEIPTS] = {"\"1041\",\"OperationSaleItemPMUQuantity\":\"14\",\"OperationSaleItemPrice\":\"6.50\"",
                                                       "\"1044\",\"OperationSaleItemPMUQuantity\":\"3\",\"OperationSaleItemPrice\":\"4.50\""};
static const char *const goods_paid[GOODS_RECEIPTS] = {"91.00", "13.50"};

static char goods_answer[GOODS_ANSWER_BYTES];
static uint32_t goods_rung;
static int32_t goods_night;
static const char *goods_hour;

static bool goods_has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static void goods_date(int32_t night, char date[WORDS_DATE_BYTES + 1]) {
    memset(date, 0, WORDS_DATE_BYTES + 1);
    (void)words_date_text(night, date, WORDS_DATE_BYTES);
}

static void goods_put_head(core_buf_t *out, uint32_t receipt) {
    static char head[GOODS_BYTES];
    char date[WORDS_DATE_BYTES + 1];
    goods_date(goods_night, date);
    (void)snprintf(head, sizeof head,
                   "{\"OperationID\":%u,\"OperationStatus\":\"NORMAL\",\"OperationType\":\"Sell\",\"OperationCompleteDate\":\"%s %s:0%u:00\","
                   "\"OperationCreateDate\":\"%s %s:0%u:00\",\"OperationCashRegisterID\":2,\"OperationPayedSum\":\"%s\"",
                   (unsigned)(GOODS_FIRST + receipt), date, goods_hour, (unsigned)receipt, date, goods_hour, (unsigned)receipt, goods_paid[receipt]);
    core_buf_put_str(out, core_str_from_cstr(head));
}

static void goods_listing(core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr("{\"status\":1,\"data\":{\"Data\":["));
    for (uint32_t receipt = 0; receipt < goods_rung; receipt++) {
        core_buf_put_str(out, core_str_from_cstr(receipt == 0 ? "" : ","));
        goods_put_head(out, receipt);
        core_buf_put_str(out, core_str_from_cstr("}"));
    }
    core_buf_put_str(out, core_str_from_cstr("],\"TotalRecords\":"));
    core_buf_put_u64(out, goods_rung);
    core_buf_put_str(out, core_str_from_cstr("}}"));
}

static void goods_receipt(core_buf_t *out, uint32_t receipt) {
    static char rest[GOODS_BYTES];
    core_buf_put_str(out, core_str_from_cstr("{\"status\":1,\"data\":"));
    goods_put_head(out, receipt);
    (void)snprintf(rest, sizeof rest,
                   ",\"OperationPosCompleteDate\":\"\",\"OperationPrice\":\"%s\",\"OperationPayments\":[{\"PaymentPayTypeID\":1,\"PaymentSum\":\"%s\"}],"
                   "\"OperationSaleItems\":[{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":%s}]}}",
                   goods_paid[receipt], goods_paid[receipt], goods_sold[receipt]);
    core_buf_put_str(out, core_str_from_cstr(rest));
}

static core_str_t goods_till(core_str_t path, core_str_t form) {
    core_buf_t out;
    if (!core_buf_init(&out, goods_answer, sizeof goods_answer)) return (core_str_t){NULL, 0};
    if (goods_has(path, "/operations-list") && goods_has(form, "OperationStatus=NORMAL")) goods_listing(&out);
    else if (goods_has(path, "/get-operation") && goods_has(form, "OperationID=501")) goods_receipt(&out, 0);
    else if (goods_has(path, "/get-operation") && goods_has(form, "OperationID=502")) goods_receipt(&out, 1);
    else return keys_kit_sent.till(path);
    return core_buf_overflow(&out) ? (core_str_t){NULL, 0} : core_buf_str(&out);
}

static bool goods_priced(void) {
    return month_kit_call("supply", "\"action\":\"set_supplier\",\"eik\":\"123456786\",\"name\":\"Invented Drinks\"") &&
           month_kit_call("supply", "\"action\":\"set_article\",\"supplier\":\"123456786\",\"code\":\"GIN\",\"name\":\"House gin\",\"unit\":\"ml\","
                                "\"pack\":700,\"stock\":\"501\"") &&
           month_kit_call("supply", "\"action\":\"submit_prices\",\"supplier\":\"123456786\",\"effective\":\"2026-01-01\","
                                "\"rows\":[{\"code\":\"GIN\",\"net_price\":\"14.70\",\"vat_percent\":20}]");
}

static bool goods_vat(void) {
    return month_kit_call("money", "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":0,\"door_vat\":0");
}

static bool goods_ring(uint32_t receipts, uint64_t wait_ms) {
    goods_rung = receipts;
    return hostsim_run_for(&clubd_kit_sim, wait_ms) == HOSTSIM_RUNNING;
}

static bool goods_stage(void) {
    goods_rung = 0;
    goods_hour = "22";
    keys_kit_sent.till_form = NULL;
    return till_kit_club(goods_registers) && goods_priced() && goods_vat();
}

static bool goods_club(uint32_t receipts) {
    if (!goods_stage() || !month_kit_line("Rent", "cost", 10)) return false;
    goods_night = eutime_local_day((int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000), 7200) - 3;
    keys_kit_sent.till_form = goods_till;
    return goods_ring(receipts, GOODS_LATE_MS);
}

static bool goods_look(const char *token) {
    static char target[GOODS_BYTES];
    char date[WORDS_DATE_BYTES + 1];
    goods_date(goods_night, date);
    (void)snprintf(target, sizeof target, "/look?at=/money/%.7s&wide=390&line=35", date);
    clubd_kit_sim.client_count = 0;
    return page_kit_get(target, token) == 200;
}

static void t_all_that_was_sold_has_a_recipe_and_a_price(ctest_t *test) {
    CHECK(test, goods_club(1) && goods_look("page01"));
    CHECK(test, page_kit_says("Goods used") && page_kit_says("\xE2\x88\x92" "14.70"));
    CHECK(test, page_kit_says("by recipe, for all 14 products sold\""));
    CHECK(test, !page_kit_says("it can become more") && !page_kit_says("known so far, it can become less"));
}

static void t_what_has_no_recipe_is_never_shown_as_the_whole(ctest_t *test) {
    CHECK(test, goods_club(2) && goods_look("page01"));
    CHECK(test, page_kit_says("\xE2\x88\x92" "14.70"));
    CHECK(test, page_kit_says("by recipe, for 14 of 17 products sold, 1 product has no recipe, it can become more\""));
    CHECK(test, page_kit_says("Stays, known so far"));
}

static void t_a_night_typed_in_by_hand_is_said_to_be_missing(ctest_t *test) {
    static char arguments[GOODS_BYTES];
    char date[WORDS_DATE_BYTES + 1];
    CHECK(test, goods_club(1));
    goods_date(goods_night - 2, date);
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"set_income\",\"date\":\"%s\",\"bar\":500,\"door\":0", date);
    CHECK(test, month_kit_call("money", arguments) && goods_look("page01"));
    CHECK(test, page_kit_says("by recipe, for 14 products sold, it can become more\"") && page_kit_says("1 night is not counted"));
}

static bool goods_said(void) {
    return page_kit_says("Goods used") || page_kit_says("14.70") || page_kit_says("by recipe") || page_kit_says("products sold");
}

static void t_only_an_owner_sees_the_goods(ctest_t *test) {
    static const char *const others[] = {"page02", "page03", "page04", "page05", "page06"};
    CHECK(test, goods_club(1) && goods_look("page01") && page_kit_says("Goods used") && page_kit_says("14.70"));
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        (void)goods_look(others[index]);
        CHECK(test, page_kit_reply[0] != '\0' && !goods_said());
    }
}

static void goods_check_fullest(ctest_t *test, uint32_t wide) {
    CHECK(test, month_kit_look("2026-12", wide));
    CHECK(test, page_kit_says("by recipe, for 14 of 17 products sold, 1 product has no recipe, it can become more\""));
    CHECK(test, page_kit_says("30 nights are not counted"));
    CHECK(test, page_kit_says("more costs") && page_kit_says("Not in the result") && !page_kit_says("too long") && !page_kit_says("could not be shown"));
    CHECK(test, month_kit_kept() <= MONTH_KIT_KEPT_MOST);
    (void)fprintf(stderr, "kept %u at %u\n", month_kit_kept(), wide);
}

static void t_sales_after_midnight_belong_to_the_fullest_month(ctest_t *test) {
    CHECK(test, goods_stage() && month_kit_full_book() && month_kit_first_nights(30) && month_kit_two_events_a_night());
    CHECK(test, eutime_day_from_text(core_str_from_cstr("2027-01-01"), &goods_night));
    goods_hour = "01";
    keys_kit_sent.till_form = goods_till;
    CHECK(test, goods_ring(GOODS_RECEIPTS, GOODS_LATE_MS));
    goods_check_fullest(test, 390);
    goods_check_fullest(test, 1200);
    goods_check_fullest(test, 1600);
}

CTEST_SUITE("page_month_goods", {"all_that_was_sold_has_a_recipe_and_a_price", t_all_that_was_sold_has_a_recipe_and_a_price},
            {"what_has_no_recipe_is_never_shown_as_the_whole", t_what_has_no_recipe_is_never_shown_as_the_whole},
            {"a_night_typed_in_by_hand_is_said_to_be_missing", t_a_night_typed_in_by_hand_is_said_to_be_missing},
            {"sales_after_midnight_belong_to_the_fullest_month", t_sales_after_midnight_belong_to_the_fullest_month},
            {"only_an_owner_sees_the_goods", t_only_an_owner_sees_the_goods})
