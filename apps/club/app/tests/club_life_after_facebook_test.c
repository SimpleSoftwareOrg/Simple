#include "apps/club/app/tests/club_life_after.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_after_facebook_live_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_corrected_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention", "approval_lost?", "draft_wait?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_unclear_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_UNCLEAR, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_deleting_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETING, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_after_facebook_live_moved_and_withdrawn_stays_calm(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_LIVE, .act = CLUB_LIFE_AFTER_MOVED_WITHDRAWN,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
}

static void club_life_after_facebook_corrected_moved_and_withdrawn_stays_calm(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_CORRECTED, .act = CLUB_LIFE_AFTER_MOVED_WITHDRAWN,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
}

CTEST_SUITE("club_life_after_facebook",
            {"live_then_the_event_moves", club_life_after_facebook_live_then_the_event_moves},
            {"live_then_the_event_is_cancelled", club_life_after_facebook_live_then_the_event_is_cancelled},
            {"live_then_a_person_edits", club_life_after_facebook_live_then_a_person_edits},
            {"live_then_a_person_withdraws", club_life_after_facebook_live_then_a_person_withdraws},
            {"live_then_an_hour_passes", club_life_after_facebook_live_then_an_hour_passes},
            {"live_then_a_restart", club_life_after_facebook_live_then_a_restart},
            {"corrected_then_the_event_moves", club_life_after_facebook_corrected_then_the_event_moves},
            {"corrected_then_the_event_is_cancelled", club_life_after_facebook_corrected_then_the_event_is_cancelled},
            {"corrected_then_a_person_edits", club_life_after_facebook_corrected_then_a_person_edits},
            {"corrected_then_a_person_withdraws", club_life_after_facebook_corrected_then_a_person_withdraws},
            {"corrected_then_an_hour_passes", club_life_after_facebook_corrected_then_an_hour_passes},
            {"corrected_then_a_restart", club_life_after_facebook_corrected_then_a_restart},
            {"unclear_then_the_event_moves", club_life_after_facebook_unclear_then_the_event_moves},
            {"unclear_then_the_event_is_cancelled", club_life_after_facebook_unclear_then_the_event_is_cancelled},
            {"unclear_then_a_person_edits", club_life_after_facebook_unclear_then_a_person_edits},
            {"unclear_then_a_person_withdraws", club_life_after_facebook_unclear_then_a_person_withdraws},
            {"unclear_then_an_hour_passes", club_life_after_facebook_unclear_then_an_hour_passes},
            {"unclear_then_a_restart", club_life_after_facebook_unclear_then_a_restart},
            {"deleting_then_the_event_moves", club_life_after_facebook_deleting_then_the_event_moves},
            {"deleting_then_the_event_is_cancelled", club_life_after_facebook_deleting_then_the_event_is_cancelled},
            {"deleting_then_a_person_edits", club_life_after_facebook_deleting_then_a_person_edits},
            {"deleting_then_a_person_withdraws", club_life_after_facebook_deleting_then_a_person_withdraws},
            {"deleting_then_an_hour_passes", club_life_after_facebook_deleting_then_an_hour_passes},
            {"deleting_then_a_restart", club_life_after_facebook_deleting_then_a_restart},
            {"live_moved_and_withdrawn_stays_calm", club_life_after_facebook_live_moved_and_withdrawn_stays_calm},
            {"corrected_moved_and_withdrawn_stays_calm", club_life_after_facebook_corrected_moved_and_withdrawn_stays_calm})
