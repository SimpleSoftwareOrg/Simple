#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { NIGHT_PATH_BYTES = 128, NIGHT_SETTING_BYTES = 2048, NIGHT_ANSWER_BYTES = 16384, NIGHT_RUN_MS = 300000, NIGHT_LATE_MS = 7200000 };
enum { NIGHT_DOOR = 1, NIGHT_BAR = 2, NIGHT_CASH = 1, NIGHT_CARD = 2 };

typedef struct night_receipt {
    uint32_t number;
    int32_t days_later;
    const char *clock;
    uint32_t reg;
    uint32_t paid_by;
    bool refund;
    bool late;
    const char *paid;
    const char *total;
    const char *lines;
} night_receipt;

static const night_receipt night_receipts[] = {
    {100, 0, "11:59:30", NIGHT_BAR, NIGHT_CASH, false, false, "5.00", "5.00", "1001:1:5.00"},
    {101, 0, "12:00:30", NIGHT_BAR, NIGHT_CASH, false, false, "18.00", "18.00", "1001:2:5.00 1002:1:8.00"},
    {102, 0, "21:10:00", NIGHT_DOOR, NIGHT_CASH, false, false, "75.00", "75.00", "2001:5:15.00"},
    {103, 0, "21:20:00", NIGHT_DOOR, NIGHT_CASH, true, false, "15.00", "15.00", "2001:1:15.00"},
    {104, 0, "22:00:00", NIGHT_BAR, NIGHT_CARD, false, false, "17.00", "17.00", "1003:3:3.00 1004:1:2.00 1001:1:4.00 TIP:1:2.00"},
    {105, 0, "22:30:00", NIGHT_BAR, NIGHT_CARD, false, false, "24.00", "24.00", "1002:4:8.00"},
    {106, 0, "23:00:00", NIGHT_BAR, NIGHT_CASH, false, false, "10.00", "10.00", "1001:2:5.00"},
    {107, 0, "23:05:00", NIGHT_BAR, NIGHT_CASH, true, false, "10.00", "10.00", "1001:2:5.00"},
    {108, 0, "23:30:00", NIGHT_BAR, NIGHT_CASH, true, false, "3.00", "3.00", "1003:1:3.00"},
    {109, 1, "11:59:30", NIGHT_BAR, NIGHT_CASH, false, true, "9.00", "9.00", "1002:1:8.00 TIP:1:1.00"},
};

static const char night_login[] = "{\"status\":1,\"data\":{\"session_id\":\"zz-invented-session\"}}";
static const char night_nothing[] = "{\"status\":1,\"data\":{\"TotalRecords\":0,\"Data\":[]}}";

static int32_t night_day;
static bool night_late_arrived;
static const char *night_lines_sign;
static const char *night_total_sign;
static char night_answer[NIGHT_ANSWER_BYTES];
static char night_setting[NIGHT_SETTING_BYTES];
static char night_at[NIGHT_PATH_BYTES];

static void night_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void night_put_group(core_buf_t *out, const char *number, const char *name) {
    night_put(out, "{\"SaleItemGroupID\":");
    night_put(out, number);
    night_put(out, ",\"SaleItemGroupName\":\"");
    night_put(out, name);
    night_put(out, "\",\"SaleItemGroupStandID\":null,\"StandName\":null,\"SaleItemGroupComment\":\"\","
                   "\"SaleItemGroupImage\":null,\"SaleItemGroupOrder\":1}");
}

static void night_put_item(core_buf_t *out, const char *number, const char *group, const char *names) {
    const char *name = names + strlen(names) + 1;
    night_put(out, "{\"SaleItemID\":");
    night_put(out, number);
    night_put(out, ",\"SaleItemStatus\":\"Normal\",\"SaleItemForbidSales\":0,\"SaleItemSellPrice\":\"5.000000\","
                   "\"SaleItemTaxGroupID\":2,\"SaleItemPrimaryMeasureUnitID\":1,\"SaleItemInventoryID\":\"");
    night_put(out, number);
    night_put(out, "\",\"SaleItemGroupID\":");
    night_put(out, group);
    night_put(out, ",\"SaleItemGroupName\":\"");
    night_put(out, names);
    night_put(out, "\",\"SaleItemName\":\"");
    night_put(out, name);
    night_put(out, "\"}");
}

static void night_menu_groups(core_buf_t *out) {
    night_put(out, "{\"status\":1,\"data\":{\"TotalRecords\":4,\"Data\":[");
    night_put_group(out, "10", "Beer");
    night_put(out, ",");
    night_put_group(out, "20", "Spirits");
    night_put(out, ",");
    night_put_group(out, "30", "");
    night_put(out, ",");
    night_put_group(out, "\"40\"", "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4");
    night_put(out, "]}}");
}

static void night_menu_items(core_buf_t *out) {
    night_put(out, "{\"status\":1,\"data\":{\"TotalRecords\":5,\"Data\":[");
    night_put_item(out, "1001", "\"10\"", "Beer\0Lager");
    night_put(out, ",");
    night_put_item(out, "1002", "\"20\"", "Spirits\0Rum");
    night_put(out, ",");
    night_put_item(out, "1003", "\"30\"", "\0Mystery");
    night_put(out, ",");
    night_put_item(out, "1004", "null", "\0Loose");
    night_put(out, ",");
    night_put_item(out, "2001", "\"40\"", "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4\0Entry");
    night_put(out, "]}}");
}

static void night_put_time(core_buf_t *out, const night_receipt *receipt) {
    char date[WORDS_DATE_BYTES + 1] = {0};
    (void)words_date_text(night_day + receipt->days_later, date, WORDS_DATE_BYTES);
    night_put(out, date);
    night_put(out, " ");
    night_put(out, receipt->clock);
}

static void night_put_head(core_buf_t *out, const night_receipt *receipt) {
    night_put(out, "{\"OperationID\":");
    core_buf_put_u64(out, receipt->number);
    night_put(out, ",\"OperationStatus\":\"NORMAL\",\"OperationType\":\"");
    night_put(out, receipt->refund ? "ReturnClient" : "Sell");
    night_put(out, "\",\"OperationCompleteDate\":\"");
    night_put_time(out, receipt);
    night_put(out, "\",\"OperationCreateDate\":\"");
    night_put_time(out, receipt);
    night_put(out, "\",\"OperationCashRegisterID\":");
    core_buf_put_u64(out, receipt->reg);
    night_put(out, ",\"OperationPayedSum\":\"");
    night_put(out, receipt->paid);
    night_put(out, "\"");
}

static void night_put_line(core_buf_t *out, core_str_t line, const char *sign) {
    core_str_t inventory = {0};
    core_str_t rest = {0};
    core_str_t quantity = {0};
    core_str_t price = {0};
    if (!core_str_split_once(line, core_str_from_cstr(":"), &inventory, &rest)) return;
    if (!core_str_split_once(rest, core_str_from_cstr(":"), &quantity, &price)) return;
    night_put(out, "{\"OperationSaleItemStatus\":\"NORMAL\",\"SaleItemInventoryID\":\"");
    core_buf_put_str(out, inventory);
    night_put(out, "\",\"OperationSaleItemPMUQuantity\":\"");
    night_put(out, sign);
    core_buf_put_str(out, quantity);
    night_put(out, "\",\"OperationSaleItemPrice\":\"");
    core_buf_put_str(out, price);
    night_put(out, "\"}");
}

static void night_put_lines(core_buf_t *out, const char *lines, const char *sign) {
    core_str_t rest = core_str_from_cstr(lines);
    core_str_t line = {0};
    for (bool more = true; more;) {
        core_str_t after = {0};
        more = core_str_split_once(rest, core_str_from_cstr(" "), &line, &after);
        night_put_line(out, more ? line : rest, sign);
        if (more) night_put(out, ",");
        rest = after;
    }
}

static void night_one(core_buf_t *out, const night_receipt *receipt) {
    night_put(out, "{\"status\":1,\"data\":");
    night_put_head(out, receipt);
    night_put(out, ",\"OperationPosCompleteDate\":\"");
    night_put_time(out, receipt);
    night_put(out, "\",\"OperationPrice\":\"");
    night_put(out, receipt->refund ? night_total_sign : "");
    night_put(out, receipt->total);
    night_put(out, "\",\"OperationPayments\":[{\"PaymentPayTypeID\":");
    core_buf_put_u64(out, receipt->paid_by);
    night_put(out, ",\"PaymentSum\":\"");
    night_put(out, receipt->paid);
    night_put(out, "\"}],\"OperationSaleItems\":[");
    night_put_lines(out, receipt->lines, receipt->refund ? night_lines_sign : "");
    night_put(out, "]}}");
}

static void night_listing(core_buf_t *out) {
    uint32_t count = 0;
    night_put(out, "{\"status\":1,\"data\":{\"Data\":[");
    for (size_t index = 0; index < sizeof night_receipts / sizeof night_receipts[0]; index++) {
        if (night_receipts[index].late && !night_late_arrived) continue;
        if (count > 0) night_put(out, ",");
        night_put_head(out, &night_receipts[index]);
        night_put(out, "}");
        count++;
    }
    night_put(out, "],\"TotalRecords\":");
    core_buf_put_u64(out, count);
    night_put(out, "}}");
}

static const night_receipt *night_asked(core_str_t form) {
    for (size_t index = 0; index < sizeof night_receipts / sizeof night_receipts[0]; index++) {
        char wanted[NIGHT_PATH_BYTES];
        (void)snprintf(wanted, sizeof wanted, "OperationID=%u", night_receipts[index].number);
        if (core_str_find(form, core_str_from_cstr(wanted)) != CORE_NPOS) return &night_receipts[index];
    }
    return NULL;
}

static bool night_has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static core_str_t night_till(core_str_t path, core_str_t form) {
    core_buf_t out;
    if (night_has(path, "/login")) return core_str_from_cstr(night_login);
    if (!core_buf_init(&out, night_answer, sizeof night_answer)) return (core_str_t){NULL, 0};
    if (night_has(path, "/get-sale-item-groups")) night_menu_groups(&out);
    else if (night_has(path, "/get-sale-items")) night_menu_items(&out);
    else if (night_has(path, "/operations-list") && night_has(form, "OperationStatus=NORMAL")) night_listing(&out);
    else if (night_has(path, "/get-operation") && night_asked(form) != NULL) night_one(&out, night_asked(form));
    else return core_str_from_cstr(night_nothing);
    return core_buf_overflow(&out) ? (core_str_t){NULL, 0} : core_buf_str(&out);
}

static bool night_stage_off(const char *off) {
    core_buf_t text;
    memset(night_setting, 0, sizeof night_setting);
    if (!core_buf_init(&text, night_setting, sizeof night_setting - 1u)) return false;
    night_put(&text, "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\nICASH_DOOR_REGISTERS=1\nICASH_BAR_REGISTERS=2\n"
                     "ICASH_CASH_PAY_TYPES=1\nICASH_CARD_PAY_TYPES=2\nICASH_TIP_ITEMS=TIP\n");
    night_put(&text, till_kit_lines);
    night_put(&text, off);
    night_late_arrived = false;
    if (!page_kit_start(night_setting)) return false;
    night_day = eutime_local_day((int64_t)(hostsim_wall_ms(&clubd_kit_sim) / 1000), 7200) - 3;
    keys_kit_sent.till_form = night_till;
    return page_kit_club() && hostsim_run_for(&clubd_kit_sim, NIGHT_RUN_MS) == HOSTSIM_RUNNING;
}

static bool night_stage(void) {
    return night_stage_off("");
}

static uint16_t night_get(const char *tail) {
    char date[WORDS_DATE_BYTES + 1] = {0};
    (void)words_date_text(night_day, date, WORDS_DATE_BYTES);
    (void)snprintf(night_at, sizeof night_at, "/look?at=/night/%s%s&wide=412&line=38", date, tail);
    return page_kit_get(night_at, "page01");
}

typedef struct night_figures {
    const char *income;
    const char *bar;
    const char *tickets;
} night_figures;

static const night_figures night_early = {
    .income = "\"total\":[{\"amount\":\"114.00\xc2\xa0\xe2\x82\xac\",\"text\":\"Income so far, VAT included. The last receipts have not been fetched yet.\"}],"
              "\"parts\":[{\"name\":\"Bar\",\"amount\":\"54.00\xc2\xa0\xe2\x82\xac\"},{\"name\":\"Door\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}],"
              "\"paid\":[{\"text\":\"Paid in cash 75.00\xc2\xa0\xe2\x82\xac, by card 41.00\xc2\xa0\xe2\x82\xac, tips at the till included\"}],"
              "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"2.00\xc2\xa0\xe2\x82\xac\"}]",
    .bar = "\"lines\":["
           "{\"name\":\"Spirits\",\"count_words\":\"\",\"amount\":\"40.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Beer\",\"count_words\":\"\",\"amount\":\"14.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"No group\",\"count_words\":\"\",\"amount\":\"8.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Discounts\",\"count_words\":\"\",\"amount\":\"\xe2\x88\x92""8.00\xc2\xa0\xe2\x82\xac\"}],"
           "\"totals\":[{\"name\":\"Together\",\"amount\":\"54.00\xc2\xa0\xe2\x82\xac\"}]"
           ",\"best\":[{\"name\":\"Best sellers\",\"sellers\":["
           "{\"name\":\"Rum\",\"count_words\":\"5 sold\",\"amount\":\"40.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Lager\",\"count_words\":\"3 sold\",\"amount\":\"14.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Mystery\",\"count_words\":\"2 sold\",\"amount\":\"6.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Loose\",\"count_words\":\"1 sold\",\"amount\":\"2.00\xc2\xa0\xe2\x82\xac\"}]}]",
    .tickets = "\"lines\":[{\"name\":\"Entry 15.00 \xe2\x82\xac\",\"count_words\":\"4 sold\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}"
               "],\"counts\":[{\"name\":\"Free entries\",\"number\":\"0\"},"
               "{\"name\":\"Visitors\",\"number\":\"4\"}],"
               "\"totals\":[{\"name\":\"Together\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}]"};

static const night_figures night_late = {
    .income = "\"total\":[{\"amount\":\"122.00\xc2\xa0\xe2\x82\xac\",\"text\":\"Income, VAT included. All receipts are in.\"}],"
              "\"parts\":[{\"name\":\"Bar\",\"amount\":\"62.00\xc2\xa0\xe2\x82\xac\"},{\"name\":\"Door\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}],"
              "\"paid\":[{\"text\":\"Paid in cash 84.00\xc2\xa0\xe2\x82\xac, by card 41.00\xc2\xa0\xe2\x82\xac, tips at the till included\"}],"
              "\"tips\":[{\"name\":\"Tips at the till\",\"amount\":\"3.00\xc2\xa0\xe2\x82\xac\"}]",
    .bar = "\"lines\":["
           "{\"name\":\"Spirits\",\"count_words\":\"\",\"amount\":\"48.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Beer\",\"count_words\":\"\",\"amount\":\"14.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"No group\",\"count_words\":\"\",\"amount\":\"8.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Discounts\",\"count_words\":\"\",\"amount\":\"\xe2\x88\x92""8.00\xc2\xa0\xe2\x82\xac\"}],"
           "\"totals\":[{\"name\":\"Together\",\"amount\":\"62.00\xc2\xa0\xe2\x82\xac\"}]"
           ",\"best\":[{\"name\":\"Best sellers\",\"sellers\":["
           "{\"name\":\"Rum\",\"count_words\":\"6 sold\",\"amount\":\"48.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Lager\",\"count_words\":\"3 sold\",\"amount\":\"14.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Mystery\",\"count_words\":\"2 sold\",\"amount\":\"6.00\xc2\xa0\xe2\x82\xac\"},"
           "{\"name\":\"Loose\",\"count_words\":\"1 sold\",\"amount\":\"2.00\xc2\xa0\xe2\x82\xac\"}]}]",
    .tickets = "\"lines\":[{\"name\":\"Entry 15.00 \xe2\x82\xac\",\"count_words\":\"4 sold\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}"
               "],\"counts\":[{\"name\":\"Free entries\",\"number\":\"0\"},"
               "{\"name\":\"Visitors\",\"number\":\"4\"}],"
               "\"totals\":[{\"name\":\"Together\",\"amount\":\"60.00\xc2\xa0\xe2\x82\xac\"}]"};

static void night_check(ctest_t *test, const night_figures *figures) {
    CHECK_EQ_U64(test, night_get(""), 200);
    CHECK(test, page_kit_says(figures->income) && !page_kit_says(figures->bar) && page_kit_says("\"words\":\"What was sold\""));
    CHECK_EQ_U64(test, night_get("/money"), 200);
    CHECK(test, page_kit_says(figures->income));
    CHECK(test, page_kit_says(figures->bar));
    CHECK(test, page_kit_says(figures->tickets));
}

static void night_play(ctest_t *test, const char *lines_sign, const char *total_sign) {
    night_lines_sign = lines_sign;
    night_total_sign = total_sign;
    CHECK(test, night_stage());
    night_check(test, &night_early);
    night_late_arrived = true;
    CHECK(test, hostsim_run_for(&clubd_kit_sim, NIGHT_LATE_MS) == HOSTSIM_RUNNING);
    night_check(test, &night_late);
}

static void t_refunds_written_below_nothing(ctest_t *test) {
    night_play(test, "-", "-");
}

static void t_refunds_written_above_nothing(ctest_t *test) {
    night_play(test, "", "");
}

static void t_refund_lines_above_and_the_total_below(ctest_t *test) {
    night_play(test, "", "-");
}

static void t_refund_lines_below_and_the_total_above(ctest_t *test) {
    night_play(test, "-", "");
}

static uint16_t night_ask(const char *address, const char *token) {
    (void)snprintf(night_at, sizeof night_at, "/look?at=%s&wide=412&line=38", address);
    return page_kit_get(night_at, token);
}

static bool night_closed(const char *token, const char *tail) {
    static char none[PAGE_KIT_REPLY_BYTES];
    static char wanted[PAGE_KIT_REPLY_BYTES];
    char date[WORDS_DATE_BYTES + 1] = {0};
    char address[NIGHT_PATH_BYTES];
    char route[NIGHT_PATH_BYTES + 16];
    const char *found;
    (void)words_date_text(night_day, date, WORDS_DATE_BYTES);
    (void)snprintf(address, sizeof address, "/night/%s/%s", date, tail);
    if (night_ask("/cases/12", token) != 200) return false;
    memcpy(none, page_kit_reply, sizeof none);
    if (night_ask(address, token) != 200 || strchr(page_kit_reply, '\n') == NULL) return false;
    (void)snprintf(route, sizeof route, "\"route\":\"%s\"", address);
    found = strstr(page_kit_reply, route);
    if (found == NULL) return strcmp(strchr(page_kit_reply, '\n'), strchr(none, '\n')) == 0;
    (void)snprintf(wanted, sizeof wanted, "%.*s\"route\":\"/cases/12\"%s", (int)(found - page_kit_reply), page_kit_reply,
                   found + strlen(route));
    return strcmp(strchr(wanted, '\n'), strchr(none, '\n')) == 0;
}

static void t_only_owners_learn_of_the_money_of_this_night(ctest_t *test) {
    static const char *const others[] = {"page02", "page03", "service_reader"};
    night_lines_sign = "-";
    night_total_sign = "-";
    CHECK(test, night_stage());
    CHECK(test, night_get("") == 200 && page_kit_says("\"words\":\"What was sold\"") && page_kit_says("/money\""));
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        char date[WORDS_DATE_BYTES + 1] = {0};
        char address[NIGHT_PATH_BYTES];
        (void)words_date_text(night_day, date, WORDS_DATE_BYTES);
        (void)snprintf(address, sizeof address, "/night/%s", date);
        if (strcmp(others[index], "service_reader") == 0) {
            clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
            clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
        }
        CHECK_EQ_U64(test, night_ask(address, others[index]), 200);
        (void)snprintf(address, sizeof address, "%s/money", date);
        CHECK(test, !page_kit_says("\"words\":\"What was sold\"") && !page_kit_says(address));
        CHECK(test, night_closed(others[index], "money"));
        CHECK(test, night_closed(others[index], "sold"));
    }
}

static bool costs_call(const char *arguments) {
    static char full[1024];
    bool fine = keys_kit_call("caller01", "money", arguments);
    const char *seen = strstr(keys_kit_reply, "seen ");
    unsigned number = 0;
    if (seen != NULL && strstr(keys_kit_reply, "confirm true") != NULL && sscanf(seen, "seen %u", &number) == 1) {
        (void)snprintf(full, sizeof full, "%s,\"confirm\":true,\"seen\":%u", arguments, number);
        fine = keys_kit_call("caller01", "money", full);
    }
    return fine;
}

static bool costs_enter(void) {
    static const char *const calls[] = {
        "\"action\":\"add_cost_line\",\"name\":\"Cloakroom\",\"how\":\"per_night\",\"result\":\"cost\"",
        "\"action\":\"set_cost_rate\",\"line\":\"Cloakroom\",\"from\":\"2026-03-01\",\"amount\":30,\"vat\":0",
        "\"action\":\"add_cost_line\",\"name\":\"New sound desk\",\"how\":\"per_night\",\"result\":\"investment\"",
        "\"action\":\"set_cost_rate\",\"line\":\"New sound desk\",\"from\":\"2026-03-01\",\"amount\":500,\"vat\":0",
        "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":20,\"door_vat\":9"};
    for (size_t index = 0; index < sizeof calls / sizeof calls[0]; index++) {
        if (!costs_call(calls[index])) return false;
    }
    return true;
}

static const char *night_blocks_of(char *kept, size_t capacity, const char *tail) {
    static const char when[] = "As of ";
    if (night_get(tail) != 200 || strchr(page_kit_reply, '\n') == NULL) return "no page";
    (void)snprintf(kept, capacity, "%s", strchr(page_kit_reply, '\n'));
    for (char *at = strstr(kept, when); at != NULL && strlen(at) >= sizeof when + 4u; at = strstr(at + 1, when)) {
        memcpy(at + sizeof when - 1u, "xx:xx", 5);
    }
    return kept;
}

static void t_with_the_word_off_the_pages_are_those_without_a_line(ctest_t *test) {
    static char money[PAGE_KIT_REPLY_BYTES];
    static char night[PAGE_KIT_REPLY_BYTES];
    static char again[PAGE_KIT_REPLY_BYTES];
    night_lines_sign = "-";
    night_total_sign = "-";
    CHECK(test, night_stage());
    CHECK(test, strcmp(night_blocks_of(money, sizeof money, "/money"), "no page") != 0);
    CHECK(test, strcmp(night_blocks_of(night, sizeof night, ""), "no page") != 0);
    CHECK(test, night_stage_off("PAGE_OFF=costs\n") && costs_enter());
    CHECK_EQ_STR(test, night_blocks_of(again, sizeof again, "/money"), money);
    CHECK_EQ_STR(test, night_blocks_of(again, sizeof again, ""), night);
}

static void t_with_a_cost_line_the_page_says_what_is_left(ctest_t *test) {
    night_lines_sign = "-";
    night_total_sign = "-";
    CHECK(test, night_stage() && costs_enter());
    CHECK_EQ_U64(test, night_get("/money"), 200);
    CHECK(test, page_kit_says("\"amount\":\"about 70.05\xc2\xa0\xe2\x82\xac\",\"text\":\"is left of this night so far.\""));
    CHECK(test, page_kit_says("\"name\":\"Cloakroom\",\"how\":\"estimate: rate for each night\""));
    CHECK(test, page_kit_says("\"how\":\"not in the result\""));
    CHECK(test, page_kit_says("\"notes\":[{\"text\":\"So far: more can come in.\"}]"));
    CHECK(test, page_kit_says("\"words\":\"What was sold\"") && !page_kit_says("\"sellers\""));
    CHECK_EQ_U64(test, night_get("/sold"), 200);
    CHECK(test, page_kit_says(night_early.bar) && page_kit_says(night_early.tickets) && !page_kit_says("Cloakroom"));
    CHECK_EQ_U64(test, night_get(""), 200);
    CHECK(test, page_kit_says("Costs and what is left") && page_kit_says("\"words\":\"What was sold\""));
    CHECK(test, !page_kit_says("Cloakroom") && !page_kit_says("Paid in cash") && !page_kit_says("Tips at the till"));
}

static bool viewer_admitted(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    return true;
}

static void t_with_the_money_page_off_what_was_sold_is_off_too(ctest_t *test) {
    CHECK(test, night_stage_off("PAGE_OFF=/night/{night}/money\n") && costs_enter());
    CHECK(test, night_closed("page01", "money"));
    CHECK(test, night_closed("page01", "sold"));
    CHECK_EQ_U64(test, night_get(""), 200);
    CHECK(test, !page_kit_says("What was sold") && !page_kit_says("Costs and what is left"));
}

static bool viewer_admitted(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    return true;
}

static void t_with_the_money_page_off_what_was_sold_is_off_too(ctest_t *test) {
    CHECK(test, night_stage_off("PAGE_OFF=/night/{night}/money\n") && costs_enter());
    CHECK(test, night_closed("page01", "money"));
    CHECK(test, night_closed("page01", "sold"));
    CHECK_EQ_U64(test, night_get(""), 200);
    CHECK(test, !page_kit_says("What was sold") && !page_kit_says("Costs and what is left"));
}

static void t_only_owners_learn_of_the_costs(ctest_t *test) {
    static const char *const others[] = {"page02", "page03"};
    night_lines_sign = "-";
    night_total_sign = "-";
    CHECK(test, night_stage() && costs_enter());
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        char date[WORDS_DATE_BYTES + 1] = {0};
        char address[NIGHT_PATH_BYTES];
        (void)words_date_text(night_day, date, WORDS_DATE_BYTES);
        (void)snprintf(address, sizeof address, "/night/%s", date);
        CHECK_EQ_U64(test, night_ask(address, others[index]), 200);
        CHECK(test, !page_kit_says("Costs and what is left") && !page_kit_says("Cloakroom"));
        CHECK(test, night_closed(others[index], "money"));
        CHECK(test, night_closed(others[index], "sold"));
    }
    char date[WORDS_DATE_BYTES + 1] = {0};
    char address[NIGHT_PATH_BYTES];
    (void)words_date_text(night_day, date, WORDS_DATE_BYTES);
    (void)snprintf(address, sizeof address, "/night/%s", date);
    CHECK(test, viewer_admitted());
    CHECK_EQ_U64(test, night_ask(address, "service_reader"), 200);
    CHECK(test, !page_kit_says("Costs and what is left") && !page_kit_says("What was sold") && !page_kit_says("Cloakroom"));
    CHECK(test, night_closed("service_reader", "money"));
    CHECK(test, night_closed("service_reader", "sold"));
}

static void t_a_night_not_begun_has_no_card_on_its_page(ctest_t *test) {
    char date[WORDS_DATE_BYTES + 1] = {0};
    char address[NIGHT_PATH_BYTES];
    CHECK(test, night_stage());
    (void)words_date_text(night_day + 30, date, WORDS_DATE_BYTES);
    (void)snprintf(address, sizeof address, "/night/%s", date);
    CHECK_EQ_U64(test, night_ask(address, "page01"), 200);
    CHECK(test, !page_kit_says("The night has not begun."));
    (void)snprintf(address, sizeof address, "/night/%s/money", date);
    CHECK_EQ_U64(test, night_ask(address, "page01"), 200);
    CHECK(test, page_kit_says("The night has not begun."));
}

CTEST_SUITE("page_money_night", {"money_off_is_sold_off", t_with_the_money_page_off_what_was_sold_is_off_too},
            {"a_night_not_begun_has_no_card", t_a_night_not_begun_has_no_card_on_its_page},
            {"word_off_is_as_no_line", t_with_the_word_off_the_pages_are_those_without_a_line},
            {"a_line_shows_what_is_left", t_with_a_cost_line_the_page_says_what_is_left},
            {"only_owners_learn_of_the_costs", t_only_owners_learn_of_the_costs},
            {"only_owners_learn_of_it", t_only_owners_learn_of_the_money_of_this_night},
            {"refunds_below_nothing", t_refunds_written_below_nothing},
            {"refunds_above_nothing", t_refunds_written_above_nothing},
            {"lines_above_total_below", t_refund_lines_above_and_the_total_below},
            {"lines_below_total_above", t_refund_lines_below_and_the_total_above})
