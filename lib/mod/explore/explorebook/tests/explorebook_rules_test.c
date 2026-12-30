#include "ctest/ctest.h"
#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

static explorebook_test_run rule_run;

static const explorebook_test_target_args live_target = {
    .version = 1, .good_version = 40, .app_first = 1, .screens_first = 1, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_LIVE, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 1, .name = "shop"};

static const explorebook_test_target_args fresh_target = {
    .version = 2, .good_version = 41, .app_first = 2, .screens_first = 0, .target = 1, .project = 2,
    .rank = EXPLORE_RANK_NEW, .kind = EXPLORE_KIND_EXPLORER, .is_on = 1, .live = 0, .name = "shop"};

static void open_live_and_new(void) {
    explorebook_test_open_base(&rule_run, &live_target, &fresh_target);
}

static evtest_rc send_one_row(uint64_t version, uint32_t target, const explore_judged_row *row) {
    explorebook_test_judged_args args = {.version = version, .target = target, .rows = row, .count = 1};
    return explorebook_test_judged(&rule_run, &args);
}

static void t_r8_a_rule_on_trial_opens_nothing(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 71, .target = 1, .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP};
    explore_judged_row row = {.rule_part = 71, .times = 999, .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP,
                              .state = EXPLORE_RULE_LOOKED};
    explorebook_test_simple_case_args case_args = {.version = 2, .cause = 8001, .rule_part = 71, .target = 1,
                                                   .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP, .runs = 3,
                                                   .came_back = 3};
    explorebook_test_again_args again = {.version = 2, .cause = 8001, .target = 1, .times = 1};
    ev_head head;
    explore_rule_changed changed;
    open_live_and_new();
    CHECK(test, send_one_row(1, 1, &row) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref)->state, EXPLORE_STATE_TRIAL);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref)->good_judged, 999);
    CHECK(test, explorebook_test_open_simple_case(&rule_run, &case_args) == 0);
    row.times = 1;
    CHECK(test, send_one_row(1, 1, &row) == EVTEST_OK);
    CHECK(test, explorebook_test_last_rule_changed(&rule_run, &head, &changed));
    CHECK_EQ_U64(test, changed.state, EXPLORE_STATE_LIVE);
    CHECK_EQ_U64(test, changed.counted, 1000);
    CHECK(test, explorebook_test_found_again(&rule_run, &again) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_test_count_slot(&rule_run, EXPLOREBOOK_BIND_CASE_OPENED), 1);
}

static void t_r8_only_a_live_version_counts_as_good(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 60, .target = 1, .rule_number = 0,
                                .rule_family = EXPLORE_FAMILY_NEVER_ALLOWED};
    explore_judged_row row = {.rule_part = 60, .times = 5000, .rule_number = 0,
                              .rule_family = EXPLORE_FAMILY_NEVER_ALLOWED, .state = EXPLORE_RULE_LOOKED};
    open_live_and_new();
    CHECK(test, send_one_row(2, 1, &row) == EVTEST_OK);
    const explorebook_rule_row *rule = explorebook_find_rule(explorebook_test_book(&rule_run), &ref);
    CHECK_EQ_U64(test, rule->state, EXPLORE_STATE_TRIAL);
    CHECK_EQ_U64(test, rule->good_judged, 0);
    CHECK(test, send_one_row(1, 1, &row) == EVTEST_OK);
    CHECK_EQ_U64(test, rule->state, EXPLORE_STATE_LIVE);
}

static void t_r8_a_rule_that_found_something_there_waits_for_a_person(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 56, .target = 1, .rule_number = 0,
                                .rule_family = EXPLORE_FAMILY_PLATFORM};
    explore_judged_row row = {.rule_part = 56, .times = 400, .rule_number = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                              .state = EXPLORE_RULE_LOOKED};
    ev_head head;
    explore_rule_changed changed;
    explore_refused refused;
    open_live_and_new();
    CHECK(test, send_one_row(1, 1, &row) == EVTEST_OK);
    uint64_t find_seq = explorebook_test_found(&rule_run, &(explorebook_test_found_args){
                                                              .version = 1, .cause = 8010, .rule_part = 56,
                                                              .target = 1, .steps = 40, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                                              .way = EXPLORE_WAY_USED, .rule_text = "focus_return"});
    CHECK(test, explorebook_test_last_rule_changed(&rule_run, &head, &changed));
    CHECK_EQ_U64(test, changed.state, EXPLORE_STATE_WAITS);
    CHECK_EQ_U64(test, changed.find, find_seq);
    row.times = 5000;
    CHECK(test, send_one_row(1, 1, &row) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref)->state, EXPLORE_STATE_WAITS);
    explorebook_test_said_args say_args = {.rule_part = 56, .target = 1, .person = 1,
                                           .rule_family = EXPLORE_FAMILY_PLATFORM, .say = EXPLORE_SAY_LIVE,
                                           .caller = EXPLORE_CALLER_PROGRAM, .answer_to = 55};
    CHECK(test, explorebook_test_rule_said(&rule_run, &say_args) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&rule_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_ONLY_A_PERSON);
    say_args.caller = EXPLORE_CALLER_PERSON;
    CHECK(test, explorebook_test_rule_said(&rule_run, &say_args) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref)->state, EXPLORE_STATE_LIVE);
}

static void t_r8_not_counted_rule_needs_a_person(ctest_t *test) {
    explorebook_rule_ref ref_nc = {.rule_part = 58, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_rule_ref ref_big = {.rule_part = 59, .rule_family = EXPLORE_FAMILY_PLATFORM};
    explore_judged_row row_nc = {.rule_part = 58, .times = 0, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                 .state = EXPLORE_RULE_NOT_COUNTED};
    explore_judged_row row_add = {.rule_part = 58, .times = 2000, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                  .state = EXPLORE_RULE_LOOKED};
    explore_judged_row row_many = {.rule_part = 59, .times = UINT32_MAX, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                   .state = EXPLORE_RULE_LOOKED};
    open_live_and_new();
    CHECK(test, send_one_row(1, 1, &row_nc) == EVTEST_OK);
    CHECK(test, send_one_row(1, 1, &row_add) == EVTEST_OK);
    CHECK(test, send_one_row(1, 1, &row_many) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref_nc)->state, EXPLORE_STATE_TRIAL);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref_big)->state, EXPLORE_STATE_TRIAL);
    explorebook_test_said_args say_args = {.rule_part = 58, .person = 1, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                           .say = EXPLORE_SAY_LIVE, .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_rule_said(&rule_run, &say_args) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref_nc)->state, EXPLORE_STATE_LIVE);
}

static void t_r8_find_on_non_live_waits_when_version_goes_live(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 61, .rule_family = EXPLORE_FAMILY_NEVER_ALLOWED};
    ev_head head;
    explore_rule_changed changed;
    open_live_and_new();
    uint64_t find_seq = explorebook_test_found(&rule_run, &(explorebook_test_found_args){
                                                              .version = 2, .cause = 8020, .rule_part = 61,
                                                              .target = 1, .steps = 12,
                                                              .rule_family = EXPLORE_FAMILY_NEVER_ALLOWED,
                                                              .way = EXPLORE_WAY_RANDOM_INPUT,
                                                              .rule_text = "ended_by_itself"});
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &ref)->state, EXPLORE_STATE_TRIAL);
    explorebook_test_target_args live2 = fresh_target;
    live2.rank = EXPLORE_RANK_LIVE;
    live2.live = 1;
    CHECK(test, explorebook_test_target(&rule_run, &live2) == EVTEST_OK);
    CHECK(test, explorebook_test_last_rule_changed(&rule_run, &head, &changed));
    CHECK_EQ_U64(test, changed.state, EXPLORE_STATE_WAITS);
    CHECK_EQ_U64(test, changed.find, find_seq);
}

static void check_rule_named_versions(ctest_t *test) {
    explorebook_rule_ref app_ref = {.rule_part = 71, .target = 1, .rule_number = 3, .rule_family = EXPLORE_FAMILY_APP};
    explorebook_rule_ref plat_ref = {.rule_part = 51, .target = 0, .rule_number = 0,
                                     .rule_family = EXPLORE_FAMILY_PLATFORM};
    explorebook_test_named_args app_old = {.version = 1, .target = 1, .rule_part = 71, .rule_number = 3,
                                           .rule_family = EXPLORE_FAMILY_APP, .rule_text = "shop.payments",
                                           .sentence = "old"};
    explorebook_test_named_args app_new = app_old;
    app_new.version = 2;
    app_new.ended = 1;
    CHECK(test, explorebook_test_rule_named(&rule_run, &app_old) == EVTEST_OK);
    uint64_t newer_seq = evtest_next_seq(&rule_run.kit.bench);
    CHECK(test, explorebook_test_rule_named(&rule_run, &app_new) == EVTEST_OK);
    CHECK(test, explorebook_test_rule_named(&rule_run, &app_old) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &app_ref)->named_seq, newer_seq);
    explorebook_test_named_args scr = {.version = 1, .rule_part = 51, .rule_family = EXPLORE_FAMILY_PLATFORM,
                                       .rule_text = "text", .sentence = "screen"};
    explorebook_test_named_args noscr = scr;
    noscr.version = 2;
    uint64_t screen_seq = evtest_next_seq(&rule_run.kit.bench);
    CHECK(test, explorebook_test_rule_named(&rule_run, &scr) == EVTEST_OK);
    CHECK(test, explorebook_test_rule_named(&rule_run, &noscr) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), &plat_ref)->named_seq, screen_seq);
}

static void t_r9_coverage_and_newest_rule_named(ctest_t *test) {
    explore_judged_row rows[3] = {
        {.rule_part = 51, .times = 10, .rule_family = EXPLORE_FAMILY_PLATFORM, .state = EXPLORE_RULE_LOOKED},
        {.rule_part = 52, .times = 0, .rule_family = EXPLORE_FAMILY_PLATFORM, .state = EXPLORE_RULE_NEVER_LOOKED},
        {.rule_part = 53, .times = 0, .rule_family = EXPLORE_FAMILY_PLATFORM, .state = EXPLORE_RULE_NOT_CHECKED},
    };
    explorebook_test_judged_args jargs = {.version = 1, .target = 1, .rows = rows, .count = 3};
    open_live_and_new();
    CHECK(test, explorebook_test_judged(&rule_run, &jargs) == EVTEST_OK);
    CHECK_EQ_U64(test, explorebook_rule_status(explorebook_test_book(&rule_run),
                                               &(explorebook_rule_ref){.rule_part = 51, .target = 1,
                                                                       .rule_family = EXPLORE_FAMILY_PLATFORM}),
                 EXPLORE_RULE_LOOKED);
    CHECK_EQ_U64(test, explorebook_rule_status(explorebook_test_book(&rule_run),
                                               &(explorebook_rule_ref){.rule_part = 52, .target = 1,
                                                                       .rule_family = EXPLORE_FAMILY_PLATFORM}),
                 EXPLORE_RULE_NEVER_LOOKED);
    CHECK_EQ_U64(test, explorebook_rule_status(explorebook_test_book(&rule_run),
                                               &(explorebook_rule_ref){.rule_part = 53, .target = 1,
                                                                       .rule_family = EXPLORE_FAMILY_PLATFORM}),
                 EXPLORE_RULE_NOT_CHECKED);
    check_rule_named_versions(test);
}

static void check_right_close(ctest_t *test) {
    ev_head head;
    explore_case_closed closed;
    explore_refused refused;
    explorebook_test_simple_case_args case_args = {.version = 1, .cause = 8050, .rule_part = 55, .target = 1,
                                                   .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    uint64_t case_one = explorebook_test_open_simple_case(&rule_run, &case_args);
    explorebook_test_said_args right = {.case_number = case_one, .answer_to = 80, .person = 5,
                                        .say = EXPLORE_SAY_RIGHT, .caller = EXPLORE_CALLER_PERSON, .with_reason = 1};
    CHECK(test, explorebook_test_rule_said(&rule_run, &right) == EVTEST_OK);
    CHECK(test, explorebook_test_last_case_closed(&rule_run, &head, &closed));
    CHECK_EQ_U64(test, closed.how, EXPLORE_HOW_RIGHT);
    explorebook_test_closed_args close_args = {.case_number = case_one, .version = 1, .cause = 8050, .app_first = 1,
                                               .screens_first = 1, .said = closed.said, .target = 1, .project = 2,
                                               .person = 5, .how = EXPLORE_HOW_RIGHT,
                                               .quiet = EXPLORE_QUIET_UNTIL_NEWER_APP};
    CHECK(test, explorebook_test_close_case(&rule_run, &close_args) == EVTEST_OK);
    CHECK(test, explorebook_test_rule_said(&rule_run, &right) == EVTEST_OK);
    CHECK(test, explorebook_test_last_refused(&rule_run, &head, &refused));
    CHECK_EQ_U64(test, refused.reason, EXPLORE_REFUSED_CASE_NOT_OPEN);
}

static void check_wrong_and_live_again(ctest_t *test, const explorebook_rule_ref *ref) {
    ev_head head;
    explore_case_closed closed;
    explorebook_test_simple_case_args cargs = {.version = 1, .cause = 8051, .rule_part = 55, .target = 1,
                                               .rule_family = EXPLORE_FAMILY_PLATFORM, .runs = 3, .came_back = 3};
    uint64_t case_two = explorebook_test_open_simple_case(&rule_run, &cargs);
    explorebook_test_said_args wrong = {.rule_part = 55, .case_number = case_two, .answer_to = 81, .person = 5,
                                        .rule_family = EXPLORE_FAMILY_PLATFORM, .say = EXPLORE_SAY_OFF,
                                        .caller = EXPLORE_CALLER_PERSON, .with_reason = 1};
    CHECK(test, explorebook_test_rule_said(&rule_run, &wrong) == EVTEST_OK);
    CHECK(test, explorebook_test_last_case_closed(&rule_run, &head, &closed));
    CHECK_EQ_U64(test, closed.how, EXPLORE_HOW_RULE_WRONG);
    CHECK_EQ_U64(test, explorebook_find_rule(explorebook_test_book(&rule_run), ref)->state, EXPLORE_STATE_OFF);
    explorebook_test_closed_args close_args = {.case_number = case_two, .version = 1, .cause = 8051, .app_first = 1,
                                               .screens_first = 1, .said = closed.said, .target = 1, .project = 2,
                                               .person = 5, .how = EXPLORE_HOW_RULE_WRONG,
                                               .quiet = EXPLORE_QUIET_UNTIL_A_PERSON};
    CHECK(test, explorebook_test_close_case(&rule_run, &close_args) == EVTEST_OK);
    cargs.version = 2;
    CHECK(test, explorebook_test_open_simple_case(&rule_run, &cargs) == 0);
    explorebook_test_said_args live_again = {.rule_part = 55, .answer_to = 82, .person = 5,
                                             .rule_family = EXPLORE_FAMILY_PLATFORM, .say = EXPLORE_SAY_LIVE,
                                             .caller = EXPLORE_CALLER_PERSON};
    CHECK(test, explorebook_test_rule_said(&rule_run, &live_again) == EVTEST_OK);
    CHECK(test, explorebook_test_open_simple_case(&rule_run, &cargs) != 0);
}

static void t_rule_said_right_and_wrong_close_cases(ctest_t *test) {
    explorebook_rule_ref ref = {.rule_part = 55, .target = 1, .rule_family = EXPLORE_FAMILY_PLATFORM};
    open_live_and_new();
    explorebook_test_promote_rule(&rule_run, 1, &ref);
    check_right_close(test);
    check_wrong_and_live_again(test, &ref);
}

CTEST_SUITE("explorebook_rules",
            {"r8_a_rule_on_trial_opens_nothing", t_r8_a_rule_on_trial_opens_nothing},
            {"r8_only_a_live_version_counts_as_good", t_r8_only_a_live_version_counts_as_good},
            {"r8_a_rule_that_found_something_there_waits_for_a_person",
             t_r8_a_rule_that_found_something_there_waits_for_a_person},
            {"r8_not_counted_rule_needs_a_person", t_r8_not_counted_rule_needs_a_person},
            {"r8_find_on_non_live_waits_when_version_goes_live", t_r8_find_on_non_live_waits_when_version_goes_live},
            {"r9_coverage_and_newest_rule_named", t_r9_coverage_and_newest_rule_named},
            {"rule_said_right_and_wrong_close_cases", t_rule_said_right_and_wrong_close_cases})
