#include "apps/club/app/tests/club_life_after.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_lost_facebook_edit_lost_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_edit_lost_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_edit_lost_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_edit_lost_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_edit_lost_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_edit_lost_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "pub_attention?"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_the_event_moves(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_MOVED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_delete_lost_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_wait", "unknown_gave_up"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_overtaken_then_the_event_is_cancelled(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_OVERTAKEN, .act = CLUB_LIFE_AFTER_CANCELLED,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_overtaken_then_a_person_withdraws(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_OVERTAKEN, .act = CLUB_LIFE_AFTER_WITHDRAW,
                                               .online = 0, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_overtaken_then_a_person_edits(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_OVERTAKEN, .act = CLUB_LIFE_AFTER_EDIT,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_overtaken_then_an_hour_passes(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_OVERTAKEN, .act = CLUB_LIFE_AFTER_LOOK,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

static void club_life_lost_facebook_overtaken_then_a_restart(ctest_t *test) {
    static const club_life_after_case story = {.state = CLUB_LIFE_AFTER_OVERTAKEN, .act = CLUB_LIFE_AFTER_RESTART,
                                               .online = 1, .channel = CLUB_LIFE_TWINS_FACEBOOK,
                                               .alerts = {"pub_attention", "draft_wait"}};
    CHECK_EQ_U64(test, club_life_after_run(&story, false), 0);
    CHECK_EQ_U64(test, club_life_after_run(&story, true), 0);
}

CTEST_SUITE("club_life_lost_facebook",
            {"edit_lost_then_the_event_moves", club_life_lost_facebook_edit_lost_then_the_event_moves},
            {"edit_lost_then_the_event_is_cancelled", club_life_lost_facebook_edit_lost_then_the_event_is_cancelled},
            {"edit_lost_then_a_person_edits", club_life_lost_facebook_edit_lost_then_a_person_edits},
            {"edit_lost_then_a_person_withdraws", club_life_lost_facebook_edit_lost_then_a_person_withdraws},
            {"edit_lost_then_an_hour_passes", club_life_lost_facebook_edit_lost_then_an_hour_passes},
            {"edit_lost_then_a_restart", club_life_lost_facebook_edit_lost_then_a_restart},
            {"delete_lost_then_the_event_moves", club_life_lost_facebook_delete_lost_then_the_event_moves},
            {"delete_lost_then_the_event_is_cancelled", club_life_lost_facebook_delete_lost_then_the_event_is_cancelled},
            {"delete_lost_then_a_person_edits", club_life_lost_facebook_delete_lost_then_a_person_edits},
            {"delete_lost_then_a_person_withdraws", club_life_lost_facebook_delete_lost_then_a_person_withdraws},
            {"delete_lost_then_an_hour_passes", club_life_lost_facebook_delete_lost_then_an_hour_passes},
            {"delete_lost_then_a_restart", club_life_lost_facebook_delete_lost_then_a_restart},
            {"overtaken_then_the_event_is_cancelled", club_life_lost_facebook_overtaken_then_the_event_is_cancelled},
            {"overtaken_then_a_person_withdraws", club_life_lost_facebook_overtaken_then_a_person_withdraws},
            {"overtaken_then_a_person_edits", club_life_lost_facebook_overtaken_then_a_person_edits},
            {"overtaken_then_an_hour_passes", club_life_lost_facebook_overtaken_then_an_hour_passes},
            {"overtaken_then_a_restart", club_life_lost_facebook_overtaken_then_a_restart})
