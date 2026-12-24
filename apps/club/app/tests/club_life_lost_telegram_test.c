#include "apps/club/app/tests/club_life_after.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static const club_life_after_case lost_edit_lost_then_the_event_moves = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_MOVED,
    .online = 1, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention", "draft_wait"}
};

static void club_life_lost_telegram_edit_lost_then_the_event_moves(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_the_event_moves, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_the_event_moves_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_the_event_moves, true), 0);
}

static const club_life_after_case lost_edit_lost_then_the_event_is_cancelled = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_CANCELLED,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention"}
};

static void club_life_lost_telegram_edit_lost_then_the_event_is_cancelled(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_the_event_is_cancelled, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_the_event_is_cancelled_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_the_event_is_cancelled, true), 0);
}

static const club_life_after_case lost_edit_lost_then_a_person_edits = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_EDIT,
    .online = 1, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention?"}
};

static void club_life_lost_telegram_edit_lost_then_a_person_edits(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_person_edits, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_a_person_edits_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_person_edits, true), 0);
}

static const club_life_after_case lost_edit_lost_then_a_person_withdraws = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_WITHDRAW,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention"}
};

static void club_life_lost_telegram_edit_lost_then_a_person_withdraws(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_person_withdraws, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_a_person_withdraws_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_person_withdraws, true), 0);
}

static const club_life_after_case lost_edit_lost_then_an_hour_passes = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_LOOK,
    .online = 1, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention?"}
};

static void club_life_lost_telegram_edit_lost_then_an_hour_passes(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_an_hour_passes, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_an_hour_passes_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_an_hour_passes, true), 0);
}

static const club_life_after_case lost_edit_lost_then_a_restart = {
    .state = CLUB_LIFE_AFTER_EDIT_LOST, .act = CLUB_LIFE_AFTER_RESTART,
    .online = 1, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "pub_attention?"}
};

static void club_life_lost_telegram_edit_lost_then_a_restart(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_restart, false), 0);
}

static void club_life_lost_telegram_edit_lost_then_a_restart_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_edit_lost_then_a_restart, true), 0);
}

static const club_life_after_case lost_delete_lost_then_the_event_moves = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_MOVED,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}
};

static void club_life_lost_telegram_delete_lost_then_the_event_moves(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_the_event_moves, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_the_event_moves_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_the_event_moves, true), 0);
}

static const club_life_after_case lost_delete_lost_then_the_event_is_cancelled = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_CANCELLED,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}
};

static void club_life_lost_telegram_delete_lost_then_the_event_is_cancelled(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_the_event_is_cancelled, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_the_event_is_cancelled_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_the_event_is_cancelled, true), 0);
}

static const club_life_after_case lost_delete_lost_then_a_person_edits = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_EDIT,
    .online = 1, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up"}
};

static void club_life_lost_telegram_delete_lost_then_a_person_edits(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_person_edits, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_a_person_edits_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_person_edits, true), 0);
}

static const club_life_after_case lost_delete_lost_then_a_person_withdraws = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_WITHDRAW,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up", "pub_attention"}
};

static void club_life_lost_telegram_delete_lost_then_a_person_withdraws(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_person_withdraws, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_a_person_withdraws_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_person_withdraws, true), 0);
}

static const club_life_after_case lost_delete_lost_then_an_hour_passes = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_LOOK,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up"}
};

static void club_life_lost_telegram_delete_lost_then_an_hour_passes(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_an_hour_passes, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_an_hour_passes_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_an_hour_passes, true), 0);
}

static const club_life_after_case lost_delete_lost_then_a_restart = {
    .state = CLUB_LIFE_AFTER_DELETE_LOST, .act = CLUB_LIFE_AFTER_RESTART,
    .online = 0, .channel = CLUB_LIFE_TWINS_TELEGRAM,
    .alerts = {"pub_wait", "unknown_gave_up"}
};

static void club_life_lost_telegram_delete_lost_then_a_restart(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_restart, false), 0);
}

static void club_life_lost_telegram_delete_lost_then_a_restart_last_advice_first(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_after_run(&lost_delete_lost_then_a_restart, true), 0);
}

CTEST_SUITE("club_life_lost_telegram",
            {"edit_lost_then_the_event_moves", club_life_lost_telegram_edit_lost_then_the_event_moves},
            {"edit_lost_then_the_event_moves_last_advice_first",
             club_life_lost_telegram_edit_lost_then_the_event_moves_last_advice_first},
            {"edit_lost_then_the_event_is_cancelled", club_life_lost_telegram_edit_lost_then_the_event_is_cancelled},
            {"edit_lost_then_the_event_is_cancelled_last_advice_first",
             club_life_lost_telegram_edit_lost_then_the_event_is_cancelled_last_advice_first},
            {"edit_lost_then_a_person_edits", club_life_lost_telegram_edit_lost_then_a_person_edits},
            {"edit_lost_then_a_person_edits_last_advice_first",
             club_life_lost_telegram_edit_lost_then_a_person_edits_last_advice_first},
            {"edit_lost_then_a_person_withdraws", club_life_lost_telegram_edit_lost_then_a_person_withdraws},
            {"edit_lost_then_a_person_withdraws_last_advice_first",
             club_life_lost_telegram_edit_lost_then_a_person_withdraws_last_advice_first},
            {"edit_lost_then_an_hour_passes", club_life_lost_telegram_edit_lost_then_an_hour_passes},
            {"edit_lost_then_an_hour_passes_last_advice_first",
             club_life_lost_telegram_edit_lost_then_an_hour_passes_last_advice_first},
            {"edit_lost_then_a_restart", club_life_lost_telegram_edit_lost_then_a_restart},
            {"edit_lost_then_a_restart_last_advice_first",
             club_life_lost_telegram_edit_lost_then_a_restart_last_advice_first},
            {"delete_lost_then_the_event_moves", club_life_lost_telegram_delete_lost_then_the_event_moves},
            {"delete_lost_then_the_event_moves_last_advice_first",
             club_life_lost_telegram_delete_lost_then_the_event_moves_last_advice_first},
            {"delete_lost_then_the_event_is_cancelled", club_life_lost_telegram_delete_lost_then_the_event_is_cancelled},
            {"delete_lost_then_the_event_is_cancelled_last_advice_first",
             club_life_lost_telegram_delete_lost_then_the_event_is_cancelled_last_advice_first},
            {"delete_lost_then_a_person_edits", club_life_lost_telegram_delete_lost_then_a_person_edits},
            {"delete_lost_then_a_person_edits_last_advice_first",
             club_life_lost_telegram_delete_lost_then_a_person_edits_last_advice_first},
            {"delete_lost_then_a_person_withdraws", club_life_lost_telegram_delete_lost_then_a_person_withdraws},
            {"delete_lost_then_a_person_withdraws_last_advice_first",
             club_life_lost_telegram_delete_lost_then_a_person_withdraws_last_advice_first},
            {"delete_lost_then_an_hour_passes", club_life_lost_telegram_delete_lost_then_an_hour_passes},
            {"delete_lost_then_an_hour_passes_last_advice_first",
             club_life_lost_telegram_delete_lost_then_an_hour_passes_last_advice_first},
            {"delete_lost_then_a_restart", club_life_lost_telegram_delete_lost_then_a_restart},
            {"delete_lost_then_a_restart_last_advice_first",
             club_life_lost_telegram_delete_lost_then_a_restart_last_advice_first})
