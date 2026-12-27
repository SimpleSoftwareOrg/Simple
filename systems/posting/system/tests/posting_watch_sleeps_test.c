#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    SLEEPS_GOOGLE = 3,
    SLEEPS_FACEBOOK = 4,
    SLEEPS_FLAGS = 3,
    SLEEPS_LOOKS_MAX = 20,
    SLEEPS_WAIT_S = 900,
    SLEEPS_LATER_S = 700
};

static void sleeps_tick(ctest_t *test, uint32_t advance_s) {
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), advance_s), EVSTEP_DONE);
}

static void sleeps_answer_503(ctest_t *test) {
    e2e_answer_spec answer = {.status = 503u, .exchanged = 1u, .body = "{}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static bool sleeps_person_asked(void) {
    return approval_kit_count(EDITORIAL_PUB_WAITS_PERSON) != 0;
}

static void sleeps_lost_send(ctest_t *test, uint8_t channel) {
    approval_kit_open(test, channel, SLEEPS_FLAGS);
    approval_kit_schedule(test, channel, POSTING_BENCH_START_UTC + 50);
    sleeps_tick(test, 1);
    sleeps_answer_503(test);
}

static void sleeps_unclear_looks(ctest_t *test) {
    for (uint32_t look = 0; look < SLEEPS_LOOKS_MAX && !sleeps_person_asked(); look++) {
        sleeps_tick(test, SLEEPS_WAIT_S);
        sleeps_answer_503(test);
    }
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_WAITS_PERSON), 1);
}

static void sleeps_person_says_online(ctest_t *test, uint8_t channel) {
    editorial_pub_live_report report = {.live_utc = POSTING_BENCH_START_UTC + 50, .channel = channel,
                                        .actor = EDITORIAL_PUB_ACTOR_PERSON, .sender = EDITORIAL_PUB_ACTOR_PERSON,
                                        .person = APPROVAL_KIT_PERSON};
    (void)publications_key(approval_kit_post()->post_id, 1u, channel, report.pub_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_PUB_LIVE_REPORT, &report, (uint32_t)sizeof report),
                 EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void sleeps_watch_looks(ctest_t *test, uint8_t channel) {
    sleeps_person_says_online(test, channel);
    sleeps_tick(test, 1);
    sleeps_tick(test, SLEEPS_LATER_S);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), 1);
}

static void sleeps_after_unclear(ctest_t *test, uint8_t channel) {
    sleeps_lost_send(test, channel);
    sleeps_unclear_looks(test);
    sleeps_watch_looks(test, channel);
}

static void t_watch_sleeps_not_after_unclear_looks_on_google(ctest_t *test) {
    sleeps_after_unclear(test, SLEEPS_GOOGLE);
}

static void t_watch_sleeps_not_after_unclear_looks_on_facebook(ctest_t *test) {
    sleeps_after_unclear(test, SLEEPS_FACEBOOK);
}

static void sleeps_after_restart(ctest_t *test, uint8_t channel) {
    sleeps_lost_send(test, channel);
    sleeps_tick(test, SLEEPS_WAIT_S);
    approval_kit_restart(test);
    sleeps_unclear_looks(test);
    sleeps_watch_looks(test, channel);
}

static void t_watch_sleeps_not_after_a_restart_in_a_look(ctest_t *test) {
    sleeps_after_restart(test, SLEEPS_GOOGLE);
    sleeps_after_restart(test, SLEEPS_FACEBOOK);
}

static void sleeps_never_answered(ctest_t *test, uint8_t channel) {
    sleeps_lost_send(test, channel);
    for (uint32_t look = 0; look < SLEEPS_LOOKS_MAX * 3u && !sleeps_person_asked(); look++) {
        sleeps_tick(test, SLEEPS_WAIT_S);
        e2e_drain_editorial(approval_kit_bench(), 3);
    }
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_WAITS_PERSON), 1);
    sleeps_watch_looks(test, channel);
}

static void t_watch_sleeps_not_after_looks_without_any_answer(ctest_t *test) {
    sleeps_never_answered(test, SLEEPS_GOOGLE);
    sleeps_never_answered(test, SLEEPS_FACEBOOK);
}

CTEST_SUITE("posting_watch_sleeps",
            {"not_after_unclear_looks_on_google", t_watch_sleeps_not_after_unclear_looks_on_google},
            {"not_after_unclear_looks_on_facebook", t_watch_sleeps_not_after_unclear_looks_on_facebook},
            {"not_after_a_restart_in_a_look", t_watch_sleeps_not_after_a_restart_in_a_look},
            {"not_after_looks_without_any_answer", t_watch_sleeps_not_after_looks_without_any_answer})
