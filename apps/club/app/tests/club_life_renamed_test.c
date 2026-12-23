#include "apps/club/app/tests/club_life_after.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_renamed_google_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_GOOGLE,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_google_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_GOOGLE,
                                               .alerts = {"pub_wait", "approval_lost?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_google_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_GOOGLE,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_google_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_GOOGLE,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_google_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_GOOGLE,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_facebook_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_facebook_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "approval_lost?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_facebook_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_facebook_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_renamed_facebook_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_RENAMED, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "approval_lost?", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

CTEST_SUITE("club_life_renamed",
            {"google_the_event_is_cancelled", club_life_renamed_google_the_event_is_cancelled},
            {"google_a_person_withdraws", club_life_renamed_google_a_person_withdraws},
            {"google_a_person_edits", club_life_renamed_google_a_person_edits},
            {"google_an_hour_passes", club_life_renamed_google_an_hour_passes},
            {"google_a_restart", club_life_renamed_google_a_restart},
            {"facebook_the_event_is_cancelled", club_life_renamed_facebook_the_event_is_cancelled},
            {"facebook_a_person_withdraws", club_life_renamed_facebook_a_person_withdraws},
            {"facebook_a_person_edits", club_life_renamed_facebook_a_person_edits},
            {"facebook_an_hour_passes", club_life_renamed_facebook_an_hour_passes},
            {"facebook_a_restart", club_life_renamed_facebook_a_restart})
