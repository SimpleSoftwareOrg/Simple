#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"

enum { WINDOW_DUE_S = 60, WINDOW_LENGTH_MS = 1200000, WINDOW_AFTER_S = 900, WINDOW_ARGS = 160 };

static char window_post[CLUB_LIFE_POST_CHARS];
static char window_pub[CLUB_LIFE_POST_CHARS];

static void window_open(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) CHECK(test, club_life_setup(number));
    CHECK(test, club_life_switch(true) && club_life_compose("window-test", CLUB_LIFE_DAY_S, window_post));
    CHECK(test, club_life_approve(window_post) && club_life_schedule(window_post, WINDOW_DUE_S));
}

static const chan_sync_item *window_item(const chan_sync_book *book, const outcall_calls *calls) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->phase != CHAN_PHASE_IN_FLIGHT && item->phase != CHAN_PHASE_CHECK_IN_FLIGHT) continue;
        for (uint32_t slot = 0; slot < calls->count && slot < OUTCALL_QUEUE_SLOTS; slot++) {
            if (calls->slots[slot].phase == OUTCALL_PHASE_QUEUED && calls->slots[slot].want.call == item->call) return item;
        }
    }
    return NULL;
}

static uint32_t window_call(void) {
    uint32_t bytes = 0;
    const outcall_calls *calls = hostsim_state(&club_sim_host, CLUB_POSTING, "outcall.calls", &bytes);
    const chan_sync_book *book = hostsim_state(&club_sim_host, CLUB_POSTING, "channels.sync", &bytes);
    const chan_sync_item *item = calls == NULL || book == NULL ? NULL : window_item(book, calls);
    if (item == NULL) return 0;
    for (uint32_t place = 0; place < CHANNELS_ID_BYTES; place++) (void)snprintf(window_pub + 2u * place, 3u, "%02x", (unsigned)item->pub_id[place]);
    return item->call;
}

static void window_reach(ctest_t *test) {
    uint64_t until;
    window_open(test);
    until = hostsim_now(&club_sim_host) + WINDOW_LENGTH_MS;
    while (window_call() == 0 && hostsim_now(&club_sim_host) < until) CHECK_EQ_I64(test, hostsim_turn(&club_sim_host), HOSTSIM_RUNNING);
    CHECK(test, window_call() != 0);
    CHECK_EQ_U64(test, club_life_telegram.sends, 0);
}

static void window_start_again(ctest_t *test, bool is_crash) {
    window_reach(test);
    if (is_crash) hostsim_crash(&club_sim_host);
    CHECK(test, (is_crash || club_sim_stopped()) && hostsim_start(&club_sim_host) == HOSTSIM_RUNNING);
}

static void window_resolve(const char *outcome) {
    char arguments[WINDOW_ARGS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"", window_pub, outcome);
    (void)club_life_call("posting", arguments);
}

static void window_ends_with_one(ctest_t *test) {
    CHECK(test, club_life_pass(WINDOW_AFTER_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
    CHECK(test, club_life_show(window_post) && strstr(club_life_reply(), "state: live") != NULL);
}

static void club_life_window_nobody_is_asked_about_a_call_that_had_not_left(ctest_t *test) {
    for (uint32_t is_crash = 0; is_crash < 2u; is_crash++) {
        window_start_again(test, is_crash != 0);
        CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
        window_ends_with_one(test);
    }
}

static void club_life_window_whatever_is_pressed_sends_once(ctest_t *test) {
    static const char *const outcomes[] = {"send_again", "online", "not_online"};
    for (uint32_t round = 0; round < 6u; round++) {
        window_start_again(test, round % 2u != 0);
        window_resolve(outcomes[round / 2u]);
        window_ends_with_one(test);
    }
}

static void club_life_window_a_withdrawal_takes_it_down(ctest_t *test) {
    window_start_again(test, false);
    (void)club_life_withdraw(window_post);
    CHECK(test, club_life_pass(WINDOW_AFTER_S));
    CHECK(test, club_life_telegram.sends <= 1u);
    CHECK_EQ_U64(test, club_life_telegram_online(""), 0);
}

static uint32_t window_restart_before(ctest_t *test, uint32_t calls) {
    const uint64_t until = hostsim_now(&club_sim_host) + WINDOW_LENGTH_MS;
    uint32_t restarts = 0;
    uint32_t last = 0;
    while (hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_now(&club_sim_host) < until) {
        const uint32_t call = window_call();
        if (call == 0 || call == last || restarts == calls) continue;
        CHECK(test, club_sim_stopped() && hostsim_start(&club_sim_host) == HOSTSIM_RUNNING);
        last = call;
        restarts += 1u;
    }
    return restarts;
}

static void window_on(ctest_t *test, uint8_t channel, uint32_t calls) {
    CHECK(test, club_life_twins_open(channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, window_restart_before(test, calls), calls);
    CHECK_EQ_U64(test, channel == CLUB_LIFE_TWINS_INSTAGRAM ? club_life_hands.posts : club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=resolve"), 0);
}

static void club_life_window_before_the_calls_on_telegram(ctest_t *test) {
    window_on(test, CLUB_LIFE_TWINS_TELEGRAM, 1u);
}

static void club_life_window_before_the_calls_on_google(ctest_t *test) {
    window_on(test, CLUB_LIFE_TWINS_GOOGLE, 2u);
}

static void club_life_window_before_the_calls_on_facebook(ctest_t *test) {
    window_on(test, CLUB_LIFE_TWINS_FACEBOOK, 1u);
}

static void club_life_window_before_the_calls_on_instagram(ctest_t *test) {
    window_on(test, CLUB_LIFE_TWINS_INSTAGRAM, 2u);
}

static bool window_service(uint32_t service) {
    static char channel[512];
    (void)snprintf(channel, sizeof channel,
                   "\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":%u,"
                   "\"enabled\":true,\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":3,\"text_max_chars\":4096,"
                   "\"caption_max_chars\":1024,\"image_rule\":1,\"image_max\":1", (unsigned)service);
    return club_life_call("posting", channel);
}

static void window_next_post_goes(ctest_t *test) {
    CHECK(test, window_service(1u) && club_life_compose("window-next", CLUB_LIFE_DAY_S, window_post));
    CHECK(test, club_life_approve(window_post) && club_life_schedule(window_post, WINDOW_DUE_S));
    CHECK(test, club_life_pass(WINDOW_AFTER_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void club_life_window_another_service_does_not_block_the_channel(ctest_t *test) {
    for (uint32_t restarts = 0; restarts < 3u; restarts++) {
        window_reach(test);
        CHECK(test, window_service(4u));
        for (uint32_t turn = 0; turn < restarts; turn++) CHECK(test, club_sim_stopped() && club_sim_again());
        window_ends_with_one(test);
        window_next_post_goes(test);
    }
}

CTEST_SUITE("club_life_window",
            {"another_service_does_not_block_the_channel", club_life_window_another_service_does_not_block_the_channel},
            {"before_the_calls_on_telegram", club_life_window_before_the_calls_on_telegram},
            {"before_the_calls_on_google", club_life_window_before_the_calls_on_google},
            {"before_the_calls_on_facebook", club_life_window_before_the_calls_on_facebook},
            {"before_the_calls_on_instagram", club_life_window_before_the_calls_on_instagram},
            {"nobody_is_asked_about_a_call_that_had_not_left", club_life_window_nobody_is_asked_about_a_call_that_had_not_left},
            {"whatever_is_pressed_sends_once", club_life_window_whatever_is_pressed_sends_once},
            {"a_withdrawal_takes_it_down", club_life_window_a_withdrawal_takes_it_down})
