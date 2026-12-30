#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/nastyserve/tests/nastyserve_kit.h"

enum { MANY = 10000, TENTH = 100000, REFUSED = 409, LONG_PATH = 300, TURNS = 64 };

static bool opens(const nastyserve_config *config) {
    return nastyserve_init(&nastykit_nasty, config);
}

static bool order_opens(const nastyserve_order *order) {
    nastyserve_config config = nastykit_config(order, 1);
    return opens(&config);
}

static void t_a_config_out_of_form_is_refused(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    CHECK(test, opens(&config));
    CHECK(test, !nastyserve_init(NULL, &config));
    CHECK(test, !opens(NULL));
    config.clock = NULL;
    CHECK(test, !opens(&config));
    config = nastykit_config(NULL, 1);
    CHECK(test, !opens(&config));
    config = nastykit_config(NULL, 0);
    config.fakes = NULL;
    CHECK(test, !opens(&config));
    config.fake_count = 0;
    CHECK(test, opens(&config));
}

static bool fake_opens(const nastyserve_fake *fake) {
    const nastyserve_config config = {.fakes = fake, .fake_count = 1, .clock = &nastykit_clock};
    return opens(&config);
}

static void t_a_fake_out_of_form_is_refused(ctest_t *test) {
    const nastyserve_fake twins[2] = {nastykit_fakes[0], nastykit_fakes[0]};
    nastyserve_config config = nastykit_config(NULL, 0);
    nastyserve_fake fake = nastykit_fakes[0];
    CHECK(test, fake_opens(&fake));
    fake.knows = NULL;
    CHECK(test, !fake_opens(&fake));
    fake = nastykit_fakes[0];
    fake.serve = NULL;
    CHECK(test, !fake_opens(&fake));
    fake = nastykit_fakes[0];
    fake.host = "";
    CHECK(test, !fake_opens(&fake));
    config.fakes = twins;
    CHECK(test, !opens(&config));
}

static void t_more_than_fits_is_refused(ctest_t *test) {
    static nastyserve_order orders[NASTYSERVE_ORDERS + 1];
    static nastyserve_fake fakes[NASTYSERVE_FAKES + 1];
    static char hosts[NASTYSERVE_FAKES + 1][2];
    nastyserve_config config;
    for (uint32_t index = 0; index <= NASTYSERVE_ORDERS; index++) {
        orders[index] = (nastyserve_order){.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = index + 1u};
    }
    for (uint32_t index = 0; index <= NASTYSERVE_FAKES; index++) {
        hosts[index][0] = "abcdefghijklmnopqrstuvwxyz"[index];
        fakes[index] = nastykit_fakes[0];
        fakes[index].host = hosts[index];
    }
    config = nastykit_config(orders, NASTYSERVE_ORDERS);
    CHECK(test, opens(&config));
    config.order_count++;
    CHECK(test, !opens(&config));
    config = (nastyserve_config){.fakes = fakes, .fake_count = NASTYSERVE_FAKES, .clock = &nastykit_clock};
    CHECK(test, opens(&config));
    config.fake_count++;
    CHECK(test, !opens(&config));
}

static void t_an_order_out_of_form_is_refused(ctest_t *test) {
    nastyserve_order order = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_SERVER_ERROR, .number = 1};
    CHECK(test, order_opens(&order));
    order.number = 0;
    CHECK(test, !order_opens(&order));
    order.number = 1;
    order.host = "else.example";
    CHECK(test, !order_opens(&order));
    order = (nastyserve_order){.host = NASTYKIT_SHOP, .number = 1};
    CHECK(test, !order_opens(&order));
    order.kind = NASTYSERVE_KINDS;
    CHECK(test, !order_opens(&order));
}

static void t_a_value_out_of_its_range_is_refused(ctest_t *test) {
    nastyserve_order order = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_SERVER_ERROR, .number = 1, .value = 599};
    CHECK(test, order_opens(&order));
    order.value = 600;
    CHECK(test, !order_opens(&order));
    order.value = 500;
    CHECK(test, order_opens(&order));
    order.value = 499;
    CHECK(test, !order_opens(&order));
    order = (nastyserve_order){.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 1};
    CHECK(test, order_opens(&order));
    order.value = 1;
    CHECK(test, !order_opens(&order));
}

static void t_two_orders_for_one_exchange_are_refused(ctest_t *test) {
    nastyserve_order orders[2] = {{.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 3},
                                  {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_BUSY, .number = 3}};
    nastyserve_config config = nastykit_config(orders, 2);
    CHECK(test, !opens(&config));
    orders[1].number = 4;
    CHECK(test, opens(&config));
    orders[1] = (nastyserve_order){.host = NASTYKIT_BANK, .kind = NASTYSERVE_BUSY, .number = 3};
    CHECK(test, opens(&config));
    orders[1] = (nastyserve_order){.host = NASTYKIT_SHOP, .kind = NASTYSERVE_MESSAGE_LATE, .number = 3};
    CHECK(test, opens(&config));
}

static void t_shares_above_the_whole_are_refused(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    config.share_ppm[NASTYSERVE_LOST] = 999999;
    config.share_ppm[NASTYSERVE_BUSY] = 1;
    config.share_ppm[NASTYSERVE_MESSAGE_LATE] = 1000000;
    CHECK(test, opens(&config));
    config.share_ppm[NASTYSERVE_BUSY] = 2;
    CHECK(test, !opens(&config));
    config.share_ppm[NASTYSERVE_BUSY] = 0;
    config.share_ppm[NASTYSERVE_MESSAGE_TWICE] = 1;
    CHECK(test, !opens(&config));
    config.share_ppm[NASTYSERVE_MESSAGE_TWICE] = 0;
    config.share_ppm[NASTYSERVE_GOOD] = 1;
    CHECK(test, !opens(&config));
}

static uint64_t now_ms(void) {
    ports_clock_t clock = simclock_port(&nastykit_clock);
    return clock.ops->now_ms(clock.ctx);
}

static void t_an_answer_exactly_at_the_deadline_still_counts(ctest_t *test) {
    nastykit_got got = nastykit_spoiled(NASTYSERVE_LATE, NASTYKIT_BUDGET_MS, NASTYKIT_ANSWER);
    CHECK(test, nastykit_body_is(&got, NASTYKIT_ANSWER));
    CHECK_EQ_U64(test, now_ms(), NASTYKIT_START_MS + NASTYKIT_BUDGET_MS);
    got = nastykit_spoiled(NASTYSERVE_LATE, NASTYKIT_BUDGET_MS + 1, NASTYKIT_ANSWER);
    CHECK_EQ_U64(test, got.outcome, HTTPS_TIMEOUT);
    CHECK_EQ_U64(test, got.reply.body_len, 0);
    CHECK_EQ_U64(test, now_ms(), NASTYKIT_START_MS + NASTYKIT_BUDGET_MS);
}

static void t_a_refusal_of_the_service_is_no_work_done(ctest_t *test) {
    CHECK(test, nastykit_open(NULL, 0));
    nastykit_shop.status = REFUSED;
    (void)nastykit_order("{\"number\":1}");
    (void)nastykit_order("{\"number\":1}");
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
    nastykit_shop.status = 201;
    (void)nastykit_order("{\"number\":1}");
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
    nastykit_shop.outcome = HTTPS_TOO_LARGE;
    (void)nastykit_order("{\"number\":1}");
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) != NULL);
}

static nastykit_got ask(const char *method, const char *path, const char *body) {
    return nastykit_send(&(nastykit_ask){.method = method, .host = NASTYKIT_SHOP, .path = path, .body = body});
}

static void t_only_the_same_request_is_the_same_work(ctest_t *test) {
    CHECK(test, nastykit_open(NULL, 0));
    (void)ask("POST", "/orders/1", "");
    (void)ask("DELETE", "/orders/1", "");
    (void)ask("POST", "/orders/2", "");
    (void)ask("POST", "/orders/1", "1");
    (void)ask("POST", "/orders/", "11");
    (void)ask("GET", "/orders/1", "");
    (void)ask("GET", "/orders/1", "");
    (void)ask("HEAD", "/orders/1", "");
    (void)ask("HEAD", "/orders/1", "");
    CHECK_EQ_U64(test, nastykit_nasty.work_count, 7);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
    (void)ask("POST", "/orders/2", "");
    (void)ask("DELETE", "/orders/1", "");
    CHECK_EQ_STR(test, nastyserve_done_twice(&nastykit_nasty, 0)->name, "DELETE " NASTYKIT_SHOP "/orders/1");
    CHECK_EQ_STR(test, nastyserve_done_twice(&nastykit_nasty, 1)->name, "POST " NASTYKIT_SHOP "/orders/2");
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 2) == NULL);
}

static void t_the_same_request_to_another_host_is_other_work(ctest_t *test) {
    const nastykit_ask bank = {.method = "POST", .host = NASTYKIT_BANK, .path = "/orders", .body = "1"};
    CHECK(test, nastykit_open(NULL, 0));
    CHECK_EQ_U64(test, nastykit_send(&bank).reply.status, 200);
    CHECK_EQ_U64(test, nastykit_order("1").reply.status, 200);
    CHECK_EQ_U64(test, nastykit_nasty.work_count, 2);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
}

static void t_the_request_is_read_before_the_answer_overwrites_it(ctest_t *test) {
    CHECK(test, nastykit_open(NULL, 0));
    (void)nastykit_order("{\"number\":1}");
    (void)nastykit_order("{\"number\":2}");
    CHECK_EQ_U64(test, nastykit_nasty.work_count, 2);
    CHECK(test, nastyserve_done_twice(&nastykit_nasty, 0) == NULL);
}

static void t_a_long_name_is_clipped(ctest_t *test) {
    char path[LONG_PATH] = "/orders/";
    memset(path + strlen(path), 'a', sizeof path - strlen(path) - 1u);
    CHECK(test, nastykit_open(NULL, 0));
    (void)ask("POST", path, "");
    path[LONG_PATH - 2] = 'b';
    (void)ask("POST", path, "");
    CHECK_EQ_U64(test, strlen(nastykit_nasty.works[0].name), NASTYSERVE_NAME_BYTES - 1);
    CHECK_EQ_U64(test, nastykit_nasty.work_count, 2);
}

static bool number_order(uint32_t number) {
    char body[] = "00000";
    for (uint32_t place = sizeof body - 1u; place > 0; place--) {
        body[place - 1u] = "0123456789"[number % 10u];
        number /= 10u;
    }
    return nastykit_order(body).outcome == HTTPS_ANSWERED;
}

static void t_more_works_than_fit_are_counted(ctest_t *test) {
    bool answered = nastykit_open(NULL, 0);
    for (uint32_t number = 0; number <= NASTYSERVE_WORKS; number++) answered = number_order(number) && answered;
    CHECK(test, answered);
    CHECK_EQ_U64(test, nastykit_nasty.counts.not_kept, 1);
    CHECK(test, number_order(NASTYSERVE_WORKS - 1));
    CHECK_EQ_U64(test, nastykit_nasty.counts.not_kept, 1);
    CHECK_EQ_U64(test, nastyserve_done_twice(&nastykit_nasty, 0)->times, 2);
}

static void t_a_fake_that_gives_up_did_not_know_the_request(ctest_t *test) {
    const nastyserve_order lost = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 1};
    nastykit_got got;
    CHECK(test, nastykit_open(&lost, 1));
    CHECK(test, nastyserve_unknown(&nastykit_nasty) == NULL);
    got = ask("POST", "/orders/nobody", "");
    CHECK_EQ_U64(test, got.outcome, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, now_ms(), NASTYKIT_START_MS);
    CHECK_EQ_STR(test, nastyserve_unknown(&nastykit_nasty), "POST " NASTYKIT_SHOP "/orders/nobody");
    (void)ask("POST", "/refunds", "");
    CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 2);
    CHECK_EQ_STR(test, nastyserve_unknown(&nastykit_nasty), "POST " NASTYKIT_SHOP "/orders/nobody");
}

static void t_a_request_the_fake_gave_up_has_taken_a_number(ctest_t *test) {
    const nastyserve_order busy = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_BUSY, .number = 2};
    CHECK(test, nastykit_open(&busy, 1));
    CHECK_EQ_U64(test, ask("POST", "/orders/nobody", "").outcome, HTTPS_UNREACHABLE);
    CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 1);
    CHECK_EQ_U64(test, nastykit_nasty.counts.exchanges, 1);
    CHECK_EQ_U64(test, nastykit_order("1").reply.status, 429);
}

static void t_a_kind_that_never_calls_the_fake_goes_first(ctest_t *test) {
    const nastyserve_kind kinds[] = {NASTYSERVE_NOT_REACHED, NASTYSERVE_BUSY, NASTYSERVE_BUSY_WAIT,
                                     NASTYSERVE_SERVER_ERROR};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        const nastyserve_order order = {.host = NASTYKIT_SHOP, .kind = kinds[index], .number = 1};
        CHECK(test, nastykit_open(&order, 1));
        (void)ask("POST", "/orders/nobody", "");
        CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, 1);
        CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 0);
        CHECK_EQ_U64(test, ask("POST", "/orders/nobody", "").outcome, HTTPS_UNREACHABLE);
        CHECK_EQ_U64(test, nastykit_nasty.counts.unknown, 1);
    }
}

static void t_exchanges_are_counted_for_each_host(ctest_t *test) {
    const nastyserve_order orders[] = {{.host = NASTYKIT_SHOP, .kind = NASTYSERVE_BUSY, .number = 2},
                                       {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_MESSAGE_LATE, .number = 1, .value = 5}};
    const nastykit_ask bank = {.method = "POST", .host = NASTYKIT_BANK, .path = "/orders"};
    nastyserve_delivery delivery;
    CHECK(test, nastykit_open(orders, 2));
    CHECK(test, nastyserve_message(&nastykit_nasty, core_str_from_cstr(NASTYKIT_BANK), &delivery));
    CHECK_EQ_U64(test, delivery.at_ms[0], NASTYKIT_START_MS);
    CHECK(test, nastyserve_message(&nastykit_nasty, core_str_from_cstr(NASTYKIT_SHOP), &delivery));
    CHECK_EQ_U64(test, delivery.times, 1);
    CHECK_EQ_U64(test, delivery.at_ms[0], NASTYKIT_START_MS + 5);
    CHECK(test, !nastyserve_message(&nastykit_nasty, core_str_from_cstr("else.example"), &delivery));
    CHECK_EQ_U64(test, nastykit_nasty.counts.messages, 2);
    CHECK_EQ_U64(test, nastykit_order("1").reply.status, 200);
    (void)ask("POST", "/refunds", "");
    CHECK_EQ_U64(test, nastykit_send(&bank).reply.status, 200);
    CHECK_EQ_U64(test, nastykit_send(&bank).reply.status, 200);
    CHECK_EQ_U64(test, nastykit_order("2").reply.status, 429);
    CHECK_EQ_U64(test, nastykit_order("3").reply.status, 200);
}

static void t_the_log_ends_when_it_is_full(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    CHECK(test, nastykit_open(NULL, 0));
    config.share_ppm[NASTYSERVE_BUSY] = NASTYSERVE_MILLION;
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index <= NASTYSERVE_LOG; index++) CHECK_EQ_U64(test, nastykit_order("1").reply.status, 429);
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, NASTYSERVE_LOG + 1);
    CHECK_EQ_U64(test, nastyserve_log_at(&nastykit_nasty, 0)->number, 1);
    CHECK_EQ_U64(test, nastyserve_log_at(&nastykit_nasty, NASTYSERVE_LOG - 1)->number, NASTYSERVE_LOG);
    CHECK(test, nastyserve_log_at(&nastykit_nasty, NASTYSERVE_LOG) == NULL);
}

static bool is_near(uint32_t count, uint32_t wanted) {
    return count > wanted - MANY / 100 && count < wanted + MANY / 100;
}

static bool is_drawn_error(uint16_t status) {
    return status >= 500 && status <= 504;
}

static void t_a_share_is_met_over_many_exchanges(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    uint32_t busy = 0;
    uint32_t errors = 0;
    nastykit_services_reset();
    config.share_ppm[NASTYSERVE_BUSY] = TENTH;
    config.share_ppm[NASTYSERVE_SERVER_ERROR] = 2 * TENTH;
    config.share_ppm[NASTYSERVE_MESSAGE_TWICE] = NASTYSERVE_MILLION;
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index < MANY; index++) {
        const uint16_t status = nastykit_order("1").reply.status;
        if (status == 429) busy++;
        if (is_drawn_error(status)) errors++;
    }
    CHECK(test, is_near(busy, MANY / 10));
    CHECK(test, is_near(errors, 2 * MANY / 10));
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, busy + errors);
}

static bool all_messages_come_twice(uint32_t count) {
    nastyserve_delivery delivery;
    for (uint32_t index = 0; index < count; index++) {
        if (!nastyserve_message(&nastykit_nasty, core_str_from_cstr(NASTYKIT_SHOP), &delivery)) return false;
        if (delivery.times != 2 || delivery.at_ms[0] != NASTYKIT_START_MS) return false;
        if (delivery.at_ms[1] <= delivery.at_ms[0] || delivery.at_ms[1] > NASTYKIT_START_MS + 3600000) return false;
    }
    return true;
}

static void t_messages_have_shares_of_their_own(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    CHECK(test, nastykit_open(NULL, 0));
    config.share_ppm[NASTYSERVE_MESSAGE_TWICE] = NASTYSERVE_MILLION;
    CHECK(test, opens(&config));
    CHECK(test, all_messages_come_twice(100));
    CHECK_EQ_U64(test, nastykit_order("1").reply.status, 200);
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, 100);
}

static void t_another_fake_does_not_move_the_choices_of_a_host(ctest_t *test) {
    const nastyserve_fake turned[2] = {nastykit_fakes[1], nastykit_fakes[0]};
    nastyserve_config config = nastykit_config(NULL, 0);
    uint16_t first[32];
    config.share_ppm[NASTYSERVE_SERVER_ERROR] = NASTYSERVE_MILLION;
    CHECK(test, nastykit_open(NULL, 0));
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index < 32; index++) first[index] = nastykit_order("1").reply.status;
    config.fakes = turned;
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index < 32; index++) CHECK_EQ_U64(test, nastykit_order("1").reply.status, first[index]);
}

static void t_two_hosts_misbehave_each_in_its_own_way(ctest_t *test) {
    const nastykit_ask bank = {.method = "POST", .host = NASTYKIT_BANK, .path = "/orders"};
    nastyserve_config config = nastykit_config(NULL, 0);
    uint32_t same = 0;
    config.share_ppm[NASTYSERVE_SERVER_ERROR] = NASTYSERVE_MILLION;
    CHECK(test, nastykit_open(NULL, 0));
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index < TURNS; index++) {
        if (nastykit_order("1").reply.status == nastykit_send(&bank).reply.status) same++;
    }
    CHECK(test, same < TURNS / 2);
}

static void t_messages_do_not_follow_the_exchanges(ctest_t *test) {
    nastyserve_config config = nastykit_config(NULL, 0);
    nastyserve_delivery delivery = {.times = 0};
    uint32_t same = 0;
    config.share_ppm[NASTYSERVE_BUSY] = NASTYSERVE_MILLION / 2;
    config.share_ppm[NASTYSERVE_MESSAGE_TWICE] = NASTYSERVE_MILLION / 2;
    CHECK(test, nastykit_open(NULL, 0));
    CHECK(test, opens(&config));
    for (uint32_t index = 0; index < TURNS; index++) {
        const bool busy = nastykit_order("1").reply.status == 429;
        CHECK(test, nastyserve_message(&nastykit_nasty, core_str_from_cstr(NASTYKIT_SHOP), &delivery));
        if (busy == (delivery.times == 2)) same++;
    }
    CHECK(test, same < TURNS);
}

CTEST_SUITE("nastyserve_edge", {"a_config_out_of_form_is_refused", t_a_config_out_of_form_is_refused},
            {"a_fake_out_of_form_is_refused", t_a_fake_out_of_form_is_refused},
            {"a_value_out_of_its_range_is_refused", t_a_value_out_of_its_range_is_refused},
            {"more_than_fits_is_refused", t_more_than_fits_is_refused},
            {"an_order_out_of_form_is_refused", t_an_order_out_of_form_is_refused},
            {"two_orders_for_one_exchange_are_refused", t_two_orders_for_one_exchange_are_refused},
            {"shares_above_the_whole_are_refused", t_shares_above_the_whole_are_refused},
            {"an_answer_exactly_at_the_deadline_still_counts", t_an_answer_exactly_at_the_deadline_still_counts},
            {"a_refusal_of_the_service_is_no_work_done", t_a_refusal_of_the_service_is_no_work_done},
            {"only_the_same_request_is_the_same_work", t_only_the_same_request_is_the_same_work},
            {"the_same_request_to_another_host_is_other_work", t_the_same_request_to_another_host_is_other_work},
            {"two_hosts_misbehave_each_in_its_own_way", t_two_hosts_misbehave_each_in_its_own_way},
            {"messages_do_not_follow_the_exchanges", t_messages_do_not_follow_the_exchanges},
            {"the_request_is_read_before_the_answer_overwrites_it", t_the_request_is_read_before_the_answer_overwrites_it},
            {"a_long_name_is_clipped", t_a_long_name_is_clipped},
            {"more_works_than_fit_are_counted", t_more_works_than_fit_are_counted},
            {"a_fake_that_gives_up_did_not_know_the_request", t_a_fake_that_gives_up_did_not_know_the_request},
            {"a_request_the_fake_gave_up_has_taken_a_number", t_a_request_the_fake_gave_up_has_taken_a_number},
            {"a_kind_that_never_calls_the_fake_goes_first", t_a_kind_that_never_calls_the_fake_goes_first},
            {"exchanges_are_counted_for_each_host", t_exchanges_are_counted_for_each_host},
            {"the_log_ends_when_it_is_full", t_the_log_ends_when_it_is_full},
            {"a_share_is_met_over_many_exchanges", t_a_share_is_met_over_many_exchanges},
            {"messages_have_shares_of_their_own", t_messages_have_shares_of_their_own},
            {"another_fake_does_not_move_the_choices_of_a_host", t_another_fake_does_not_move_the_choices_of_a_host})
