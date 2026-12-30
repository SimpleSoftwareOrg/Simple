#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/order/tests/order_kit.h"

enum { ONE = 1, CHANGE = 7, LATER = 8 };

static const order_try *now_of(uint32_t project) {
    return &order_kit_line(project)->now;
}

static order_kit_reply green_says(void) {
    return (order_kit_reply){.verdict = BUILDASK_GREEN, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4};
}

typedef enum spoil {
    SPOIL_STORED = 1,
    SPOIL_GAP,
    SPOIL_FEWER_COVERED,
    SPOIL_LEVEL,
    SPOIL_ANOTHER_ANSWER,
    SPOIL_LOST,
    SPOIL_FAULT,
    SPOIL_WITHDRAWN,
    SPOIL_NOT_READABLE,
    SPOIL_NOTHING_REQUIRED,
    SPOIL_FEWER_REQUIRED,
    SPOIL_LENGTH,
    SPOIL_NO_CHECKS,
    SPOIL_NOT_CLAIMED,
    SPOIL_IDLE_CHECK,
    SPOIL_FEWER_CHECKS,
    SPOIL_TRIAL_CHECK
} spoil;

typedef struct verdict_case {
    spoil what;
    uint8_t verdict;
    uint8_t reason;
    bool goes;
} verdict_case;

static void spoil_count(order_kit_reply *says, spoil what) {
    if (what == SPOIL_FEWER_COVERED) says->covered--;
    if (what == SPOIL_NOTHING_REQUIRED) says->required = 0;
    if (what == SPOIL_FEWER_REQUIRED) says->required--;
    if (what == SPOIL_NOTHING_REQUIRED || what == SPOIL_FEWER_REQUIRED) says->covered = says->required;
}

static void spoil_word(order_kit_reply *says, spoil what) {
    if (what == SPOIL_GAP) says->not_covered = "tool-tests";
    if (what == SPOIL_NOT_CLAIMED) says->verdict = BUILDASK_NOT_PROVEN;
    if (what == SPOIL_FAULT) says->verdict = BUILDASK_MACHINE_FAULT;
    if (what == SPOIL_WITHDRAWN) says->what = LANDING_CAME_WITHDRAWN;
    if (what == SPOIL_NOT_READABLE) says->what = LANDING_CAME_NOT_READABLE;
    if (what == SPOIL_LEVEL) says->level = BUILDASK_REHEARSAL;
}

static bool answers_spoiled(order_stage stage, spoil what) {
    order_kit_reply says = green_says();
    if (stage == ORDER_HOSTED) says.required = ORDER_KIT_JOBS;
    if (stage == ORDER_HOSTED) says.covered = ORDER_KIT_JOBS;
    says.stored = what == SPOIL_STORED ? 1 : 0;
    says.another_answer = what == SPOIL_ANOTHER_ANSWER;
    says.lost = what == SPOIL_LOST;
    says.cut = what == SPOIL_LENGTH;
    says.without_checks = what == SPOIL_NO_CHECKS;
    says.idle_check = what == SPOIL_IDLE_CHECK;
    says.fewer_checks = what == SPOIL_FEWER_CHECKS;
    says.trial_check = what == SPOIL_TRIAL_CHECK;
    spoil_count(&says, what);
    spoil_word(&says, what);
    return order_kit_answers(ONE, &says);
}

static bool goes_unproven(void) {
    return order_kit_count(ORDER_WORLD_LEFT) == 1 && order_kit_last_left()->why == LANDING_LEFT_NO_PROOF && order_kit_last_left()->costs == 0;
}

static void play_verdicts(ctest_t *test, order_stage stage, const verdict_case *cases, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, stage) && answers_spoiled(stage, cases[index].what), true);
        CHECK_EQ_U64(test, order_kit_last_told()->verdict, cases[index].verdict);
        CHECK_EQ_U64(test, order_kit_last_told()->reason, cases[index].reason);
        CHECK_EQ_U64(test, now_of(ONE)->out, 0);
        CHECK_EQ_U64(test, order_kit_tick(1), true);
        CHECK_EQ_U64(test, goes_unproven(), cases[index].goes);
    }
}

static void t_a_build_that_proves_nothing(ctest_t *test) {
    static const verdict_case cases[] = {
        {SPOIL_STORED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_FRESH, false},
        {SPOIL_GAP, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED, true},
        {SPOIL_FEWER_COVERED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED, true},
        {SPOIL_NO_CHECKS, LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING, true},
        {SPOIL_FEWER_CHECKS, LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING, true},
        {SPOIL_TRIAL_CHECK, LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING, true},
        {SPOIL_LEVEL, LANDING_VERDICT_LOWER_LEVEL, 0, false},
        {SPOIL_ANOTHER_ANSWER, LANDING_VERDICT_OTHER_QUESTION, 0, false},
        {SPOIL_LOST, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_FAULT, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_LENGTH, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_WITHDRAWN, LANDING_VERDICT_NO_ANSWER, 0, false},
        {SPOIL_NOT_READABLE, LANDING_VERDICT_MACHINE_FAULT, 0, false},
    };
    play_verdicts(test, ORDER_BUILDS, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_hosted_run_that_proves_nothing(ctest_t *test) {
    static const verdict_case cases[] = {
        {SPOIL_NOTHING_REQUIRED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOTHING_REQUIRED, true},
        {SPOIL_FEWER_REQUIRED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING, true},
        {SPOIL_FEWER_COVERED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED, true},
        {SPOIL_GAP, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_COVERED, true},
        {SPOIL_NOT_CLAIMED, LANDING_VERDICT_NOT_PROVEN, BUILDASK_NOT_CLAIMED, true},
        {SPOIL_IDLE_CHECK, LANDING_VERDICT_NOT_PROVEN, BUILDASK_CHECK_MISSING, true},
        {SPOIL_FAULT, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_ANOTHER_ANSWER, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_LOST, LANDING_VERDICT_MACHINE_FAULT, 0, false},
        {SPOIL_WITHDRAWN, LANDING_VERDICT_NO_ANSWER, 0, false},
    };
    play_verdicts(test, ORDER_HOSTED, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_last_failure_gives_back(ctest_t *test) {
    order_kit_reply fault = green_says();
    fault.what = LANDING_CAME_WITHDRAWN;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS), true);
    uint32_t wait = ORDER_WAIT_LEAST_S;
    for (uint32_t count = 1; count < ORDER_FAILURES_MOST; count++) {
        CHECK_EQ_U64(test, order_kit_answers(ONE, &fault), true);
        CHECK_EQ_U64(test, now_of(ONE)->failures, count);
        CHECK_EQ_U64(test, order_kit_tick(wait - 1) && order_kit_count(ORDER_WORLD_ASKED) == 0, true);
        CHECK_EQ_U64(test, order_kit_tick(1), true);
        wait += wait;
    }
    CHECK_EQ_U64(test, order_kit_answers(ONE, &fault) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_NO_ANSWER);
    CHECK_EQ_U64(test, order_kit_last_left()->costs, 0);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost, 1);
}

static void t_a_change_nobody_can_prove_shuts_no_door(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS), true);
    for (uint32_t count = 0; count < ORDER_FAILURES_MOST; count++) {
        CHECK_EQ_U64(test, answers_spoiled(ORDER_BUILDS, SPOIL_WITHDRAWN) && order_kit_tick(ORDER_WAIT_MOST_S), true);
    }
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost, 1);
    CHECK_EQ_U64(test, order_kit_ready(LATER, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    CHECK_EQ_U64(test, answers_spoiled(ORDER_BUILDS, SPOIL_GAP) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, goes_unproven(), true);
    CHECK_EQ_U64(test, order_kit_line(ONE)->doors, 0);
}

static void t_a_second_try_says_what_it_repeats(ctest_t *test) {
    landing_asked asked;
    order_kit_reply says = green_says();
    says.stored = 1;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_answers(ONE, &says) && order_kit_tick(ORDER_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_ASKED, 0, &asked, sizeof asked), true);
    CHECK_EQ_U64(test, asked.form, LANDING_FORM_GREEN);
    CHECK_EQ_U64(test, asked.why, LANDING_ASKS_AGAIN);
    CHECK_EQ_U64(test, asked.about, 2);
    CHECK_EQ_U64(test, asked.build, 3);
    CHECK_EQ_U64(test, asked.try, 2);
}

static void t_another_key_says_nothing(ctest_t *test) {
    order_kit_reply says = green_says();
    says.another_key = true;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_TOLD), 0);
    CHECK_EQ_U64(test, now_of(ONE)->stage == ORDER_BUILDS && now_of(ONE)->out == 1, true);
}

static bool sends_back(order_stage stage, uint32_t red, uint32_t red_checks) {
    order_kit_reply says = green_says();
    says.verdict = BUILDASK_RED;
    says.red = red;
    says.red_checks = red_checks;
    return order_kit_stands_at(CHANGE, stage) && order_kit_answers(ONE, &says);
}

static void t_a_red_test_sends_back_with_its_name(ctest_t *test) {
    static const char name[] = "//lib/a:a_test";
    CHECK_EQ_U64(test, sends_back(ORDER_BUILDS, 2, 0), true);
    CHECK_EQ_U64(test, order_kit_last_told()->reds == 2 && order_kit_last_told()->named == 2, true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_CHECK_NAMED), 2);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_RED);
    CHECK_EQ_U64(test, order_kit_last_left()->costs, 1);
    CHECK_EQ_U64(test, order_kit_last_left()->check, 1);
    CHECK_EQ_U64(test, order_kit_last_left()->landing, 4);
    ev_bytes tail = order_kit_tail(ORDER_WORLD_LEFT, 0, sizeof(landing_left));
    CHECK_EQ_U64(test, tail.len, sizeof name - 1);
    CHECK_EQ_U64(test, tail.len == sizeof name - 1 && memcmp(tail.bytes, name, tail.len) == 0, true);
    CHECK_EQ_U64(test, order_change_of(order_kit_book(), CHANGE) == NULL, true);
}

static void t_two_new_names_get_two_numbers(ctest_t *test) {
    landing_check_named named;
    CHECK_EQ_U64(test, sends_back(ORDER_BUILDS, 2, 0), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_CHECK_NAMED, 0, &named, sizeof named) && named.check == 1, true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_CHECK_NAMED, 1, &named, sizeof named) && named.check == 2, true);
}

static void t_a_red_about_the_old_version_sends_nobody_back(ctest_t *test) {
    order_kit_reply says = green_says();
    says.verdict = BUILDASK_RED;
    says.red = 1;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_BUILDS) && order_kit_leaves(CHANGE) && order_kit_offer(CHANGE, 2, ONE), true);
    CHECK_EQ_U64(test, order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_last_told()->verdict, LANDING_VERDICT_RED);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LEFT), 0);
    CHECK_EQ_U64(test, order_change_of(order_kit_book(), CHANGE)->version, 2);
}

static void t_a_red_check_sends_back_too(ctest_t *test) {
    CHECK_EQ_U64(test, sends_back(ORDER_BUILDS, 0, 1), true);
    CHECK_EQ_U64(test, order_kit_last_told()->reds, 1);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_RED);
    CHECK_EQ_U64(test, order_kit_tail(ORDER_WORLD_LEFT, 0, sizeof(landing_left)).len, sizeof "ranges" - 1);
}

static void t_a_name_keeps_its_number(ctest_t *test) {
    CHECK_EQ_U64(test, sends_back(ORDER_BUILDS, 1, 0), true);
    CHECK_EQ_U64(test, order_kit_ready(LATER, ONE) && order_kit_until(ONE, ORDER_BUILDS), true);
    order_kit_reply says = {.verdict = BUILDASK_RED, .red = 1, .level = BUILDASK_SHARED_MACHINE, .required = 4, .covered = 4};
    CHECK_EQ_U64(test, order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_CHECK_NAMED), 0);
    CHECK_EQ_U64(test, order_kit_last_left()->change, LATER);
    CHECK_EQ_U64(test, order_kit_last_left()->check, 1);
}

static void t_a_red_hosted_run_sends_back(ctest_t *test) {
    for (uint32_t red = 0; red < 2; red++) {
        CHECK_EQ_U64(test, sends_back(ORDER_HOSTED, red, 1 - red), true);
        CHECK_EQ_U64(test, order_kit_last_told()->verdict, LANDING_VERDICT_RED);
        CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_RED);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_OPENED), 0);
    }
}

static void t_no_green_word_hides_a_red_check(ctest_t *test) {
    order_kit_reply says = {.verdict = BUILDASK_GREEN, .red_checks = 1, .level = BUILDASK_SHARED_MACHINE, .required = ORDER_KIT_JOBS,
                           .covered = ORDER_KIT_JOBS};
    for (uint32_t trial = 0; trial < 2; trial++) {
        says.red_on_trial = trial != 0;
        CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_HOSTED) && order_kit_answers(ONE, &says), true);
        CHECK_EQ_U64(test, order_kit_last_told()->verdict, LANDING_VERDICT_RED);
        CHECK_EQ_U64(test, order_kit_last_told()->named == 1 && order_kit_last_left()->why == LANDING_LEFT_RED, true);
        CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_OPENED), 0);
    }
}

typedef struct list_case {
    const char *lists;
    uint32_t count;
} list_case;

static uint32_t count_of(const char *lists) {
    landing_listed listed;
    order_kit_reply says = {.lists = lists};
    if (!order_kit_stands_at(CHANGE, ORDER_LISTS) || !order_kit_answers(ONE, &says)) return UINT32_MAX;
    if (order_kit_count(ORDER_WORLD_TOLD) != 0) return order_kit_last_told()->verdict == LANDING_VERDICT_MACHINE_FAULT ? 0 : UINT32_MAX;
    if (!order_kit_out(ORDER_WORLD_LISTED, 0, &listed, sizeof listed)) return UINT32_MAX;
    return order_kit_count(ORDER_WORLD_ASKED) == 1 ? listed.count : UINT32_MAX;
}

static void t_only_a_clean_list_is_a_list(ctest_t *test) {
    static const list_case cases[] = {
        {"//a:t //b:t\n//a:t //b:t\n", 2}, {"//a:t //b:t\n\n", 2}, {"//a:t\n//0:t //a:t //b:t\n", 1},
        {"//b:t //a:t\n//a:t\n", 0},      {"//a:t //a:t\n\n", 0}, {"//a:t  //b:t\n//a:t\n", 0},
        {"//a:t\n//b:t //a:t\n", 0},      {"//a:t\n//b:t", 0},     {"//a:t\n//b:t\n//c:t\n", 0},
        {"//a:t", 0},                      {"//a:t //b\n//a:t \n", 0},      {" //a:t\n//a:t\n", 0},
    };
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_U64(test, index * 10 + count_of(cases[index].lists), index * 10 + cases[index].count);
    }
}

static const landquestion *question_after(const char *lists) {
    static landquestion question;
    order_kit_reply says = {.lists = lists};
    memset(&question, 0, sizeof question);
    if (!order_kit_stands_at(CHANGE, ORDER_LISTS) || !order_kit_answers(ONE, &says) || !order_kit_until(ONE, ORDER_BUILDS)) return &question;
    if (landquestion_read((core_str_t){now_of(ONE)->text, now_of(ONE)->text_bytes}, &question) != LANDQUESTION_FINE) question.gone_count = UINT32_MAX;
    return &question;
}

static bool is_gone(const char *lists, uint32_t count, const char *names) {
    uint8_t digest[LANDING_DIGEST_BYTES];
    const landquestion *question = question_after(lists);
    core_str_t text = core_str_from_cstr(names);
    if (question->target_count == 0 || question->gone_count != count) return false;
    if (count == 0) return question->gone.bytes[0] == 0 && memcmp(question->gone.bytes, question->gone.bytes + 1, sizeof digest - 1) == 0;
    return sha256_of(text.ptr, text.len, digest) && memcmp(digest, question->gone.bytes, sizeof digest) == 0;
}

static void t_the_question_says_what_is_gone(ctest_t *test) {
    CHECK_EQ_U64(test, is_gone("//a:t //b:t\n//a:t //c:t\n", 1, "//c:t"), true);
    CHECK_EQ_U64(test, is_gone("//a:t //b:t //c:t\n//b:t //c:t\n", 0, ""), true);
    CHECK_EQ_U64(test, is_gone("//b:t\n//a:t //b:t //c:t\n", 2, "//a:t //c:t"), true);
}

static void t_a_list_has_the_digest_of_its_names(ctest_t *test) {
    static const uint8_t two_names[] = {254, 121, 177, 186, 202, 89, 253, 103};
    static const uint8_t names_ahead[] = {199, 38, 16, 195, 82, 133, 87, 205};
    landing_listed listed;
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_LISTS) && order_kit_lists(ONE), true);
    CHECK_EQ_U64(test, order_kit_out(ORDER_WORLD_LISTED, 0, &listed, sizeof listed), true);
    CHECK_EQ_U64(test, memcmp(listed.targets, two_names, sizeof two_names), 0);
    CHECK_EQ_U64(test, memcmp(listed.ahead_targets, names_ahead, sizeof names_ahead), 0);
}

static void t_a_list_that_was_taken_back_is_none(ctest_t *test) {
    order_kit_reply says = {.lists = "//a:t\n//a:t\n", .what = LANDING_CAME_NOT_READABLE};
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_LISTS) && order_kit_answers(ONE, &says), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_LISTED), 0);
    CHECK_EQ_U64(test, order_kit_last_told()->verdict, LANDING_VERDICT_MACHINE_FAULT);
}

static void t_an_empty_list_goes_elsewhere(ctest_t *test) {
    order_kit_reply says = {.lists = "\n//a:t\n"};
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_LISTS) && order_kit_answers(ONE, &says) && order_kit_tick(1), true);
    CHECK_EQ_U64(test, order_kit_last_left()->why, LANDING_LEFT_NO_PROOF);
    CHECK_EQ_U64(test, order_kit_line(ONE)->lost, 0);
}

static void t_a_commit_that_does_not_come(ctest_t *test) {
    CHECK_EQ_U64(test, order_kit_stands_at(CHANGE, ORDER_COMMITS) && order_kit_commits(ONE, LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, now_of(ONE)->failures == 1 && now_of(ONE)->out == 0, true);
    CHECK_EQ_U64(test, order_kit_tick(ORDER_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, order_kit_count(ORDER_WORLD_FIT_WANTED), 1);
    CHECK_EQ_U64(test, order_kit_commits(ONE, LANDING_FITTED_FITS), true);
    CHECK_EQ_U64(test, now_of(ONE)->stage == ORDER_HOSTED && now_of(ONE)->failures == 0, true);
}

CTEST_SUITE("order_answer", {"a_build_that_proves_nothing", t_a_build_that_proves_nothing},
            {"a_hosted_run_that_proves_nothing", t_a_hosted_run_that_proves_nothing},
            {"the_last_failure_gives_back", t_the_last_failure_gives_back},
            {"a_change_nobody_can_prove_shuts_no_door", t_a_change_nobody_can_prove_shuts_no_door},
            {"a_second_try_says_what_it_repeats", t_a_second_try_says_what_it_repeats},
            {"another_key_says_nothing", t_another_key_says_nothing},
            {"a_red_test_sends_back_with_its_name", t_a_red_test_sends_back_with_its_name},
            {"two_new_names_get_two_numbers", t_two_new_names_get_two_numbers},
            {"a_red_about_the_old_version_sends_nobody_back", t_a_red_about_the_old_version_sends_nobody_back},
            {"a_red_check_sends_back_too", t_a_red_check_sends_back_too}, {"a_name_keeps_its_number", t_a_name_keeps_its_number},
            {"no_green_word_hides_a_red_check", t_no_green_word_hides_a_red_check},
            {"a_red_hosted_run_sends_back", t_a_red_hosted_run_sends_back}, {"only_a_clean_list_is_a_list", t_only_a_clean_list_is_a_list},
            {"the_question_says_what_is_gone", t_the_question_says_what_is_gone},
            {"a_list_has_the_digest_of_its_names", t_a_list_has_the_digest_of_its_names},
            {"a_list_that_was_taken_back_is_none", t_a_list_that_was_taken_back_is_none},
            {"an_empty_list_goes_elsewhere", t_an_empty_list_goes_elsewhere},
            {"a_commit_that_does_not_come", t_a_commit_that_does_not_come})
