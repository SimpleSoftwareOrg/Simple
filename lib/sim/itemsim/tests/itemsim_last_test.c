#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

static const stagetable_step r21_path[] = {
    STAGETABLE_EXAMPLES, STAGETABLE_REPAIR, STAGETABLE_RULE_CHECK,
    STAGETABLE_READERS, STAGETABLE_LANDED, STAGETABLE_LIVE_FOR_ONE,
    STAGETABLE_EXAMPLE_RESULTS, STAGETABLE_APPROVAL,
};

static const itemsim_fact r21_rel = {.kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1, .item = 1};
static const itemsim_fact r21_ask = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 3, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LIVE_ONLY_FOR_YOU, .person = ITEMSIM_PERSON_ASKER, .paper = 1};
static const itemsim_fact r21_silent = {
    .kind = ITEMSIM_FACT_ASK_SETTLED, .minute = ITEMSIM_MONTH_MINUTES, .item = 1, .ask = 1};
static const itemsim_fact r21_end = {
    .kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = ITEMSIM_MONTH_MINUTES + 1, .item = 1, .flag_third = true};
static const itemsim_fact inc_early = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 5, .item = 1, .close_how = ITEMBOOK_DONE};
static const itemsim_fact inc_guard = {
    .kind = ITEMSIM_FACT_FAULT_CLOSED, .minute = ITEMSIM_WEEK_MINUTES, .item = 1};
static const itemsim_fact inc_after = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = ITEMSIM_WEEK_MINUTES + 1, .item = 1, .close_how = ITEMBOOK_DONE};

static itemsim_error walk_r21_path(uint64_t item) {
    for (size_t index = 0; index < sizeof r21_path / sizeof r21_path[0]; index++) {
        itemsim_fact move = {.kind = ITEMSIM_FACT_ITEM_MOVED, .minute = 2, .item = item, .stage = r21_path[index]};
        itemsim_error err = itemsim_kit_apply(&move);
        if (err != ITEMSIM_OK) return err;
    }
    return ITEMSIM_OK;
}

static void t_r21_a_month_of_silence_sends_nothing_to_others(ctest_t *test) {
    CHECK(test, itemsim_approval_waits(ASKBOOK_LIVE_ONLY_FOR_YOU, ITEMSIM_MONTH_MINUTES));
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 30, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r21_rel), ITEMSIM_OK);
    CHECK_EQ_U64(test, walk_r21_path(1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r21_ask), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r21_silent), ITEMSIM_E_SILENT_PUBLIC);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r21_end), ITEMSIM_E_UNAPPROVED);
    CHECK(test, !itemsim_kit_runner.state.meta[0].live_others);
    CHECK_EQ_U64(test, itemsim_end_of(&itemsim_kit_runner.state, 1), ITEMSIM_END_STAYS_FOR_ONE);
}

static void t_last_group_cases_hold(ctest_t *test) {
    itemsim_result res;
    for (uint32_t number = 34; number <= 41; number++) {
        res = itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(number));
        CHECK_EQ_U64(test, res.error, ITEMSIM_OK);
    }
    res = itemsim_run_case(&itemsim_kit_runner, itemsim_case_of(35));
    CHECK_EQ_U64(test, res.actual_end, ITEMSIM_END_STAYS_FOR_ONE);
    CHECK(test, !itemsim_kit_runner.state.meta[0].live_others);
}

static const itemsim_fact inc_early_app = {
    .kind = ITEMSIM_FACT_ITEM_CLOSED, .minute = 5, .item = 1, .close_how = ITEMBOOK_APPROVED};
static const itemsim_fact stale_a1 = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 2, .item = 1, .ask = 1,
    .ask_kind = ASKBOOK_LIVE_ONLY_FOR_YOU, .person = ITEMSIM_PERSON_ASKER, .paper = 1};
static const itemsim_fact stale_y1 = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 3, .item = 1, .ask = 1,
    .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact stale_stop = {
    .kind = ITEMSIM_FACT_RELEASE_STOPPED, .minute = 4, .item = 1};
static const itemsim_fact stale_undo = {
    .kind = ITEMSIM_FACT_ITEM_UNDONE, .minute = 5, .item = 1};
static const itemsim_fact stale_rel2 = {
    .kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 8, .item = 1};
static const itemsim_fact stale_a2 = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 9, .item = 1, .ask = 2,
    .ask_kind = ASKBOOK_LIVE_ONLY_FOR_YOU, .person = ITEMSIM_PERSON_ASKER, .paper = 2};
static const itemsim_fact stale_sb2 = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 10, .item = 1, .ask = 2,
    .ask_answer = ASKBOOK_SEND_BACK, .person = ITEMSIM_PERSON_ASKER};
static const itemsim_fact stale_end = {
    .kind = ITEMSIM_FACT_RELEASE_ENDED, .minute = 11, .item = 1, .flag_third = true};
static const itemsim_fact no_one_open = {
    .kind = ITEMSIM_FACT_ITEM_OPENED, .minute = 0, .item = 1, .cause = 32,
    .item_kind = ITEMBOOK_WISH, .origin = ITEMBOOK_OWNER,
    .sight = ITEMBOOK_PUBLIC, .table_kind = STAGETABLE_SMALL, .flag_second = true};
static const itemsim_fact no_one_rel = {
    .kind = ITEMSIM_FACT_RELEASE_ORDERED, .minute = 1, .item = 1, .flag_second = false};

static const itemsim_fact inc_app_open = {
    .kind = ITEMSIM_FACT_ASK_OPENED, .minute = 2, .item = 1, .ask = 9,
    .ask_kind = ASKBOOK_APPROVE, .person = ITEMSIM_PERSON_OWNER, .paper = 9};
static const itemsim_fact inc_app_yes = {
    .kind = ITEMSIM_FACT_ASK_ANSWERED, .minute = 3, .item = 1, .ask = 9,
    .ask_answer = ASKBOOK_YES, .person = ITEMSIM_PERSON_OWNER, .flag_first = true};

static void t_incident_cannot_close_without_guard(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 31, STAGETABLE_INCIDENT, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_early), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_early_app), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_app_open), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_app_yes), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_early_app), ITEMSIM_E_UNAPPROVED);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_guard), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_after), ITEMSIM_OK);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 33, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&inc_early_app), ITEMSIM_E_UNAPPROVED);
}

static void t_stale_approval_and_one_person_refused(ctest_t *test) {
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_open_item(1, 34, STAGETABLE_SMALL, false), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&r21_rel), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_a1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_y1), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_stop), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_undo), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_rel2), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_a2), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_sb2), ITEMSIM_OK);
    CHECK_EQ_U64(test, itemsim_kit_apply(&stale_end), ITEMSIM_E_UNAPPROVED);
    CHECK(test, !itemsim_kit_runner.state.meta[0].live_others);
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_apply(&no_one_open), ITEMSIM_OK);
    CHECK(test, !itemsim_kit_runner.state.meta[0].one_person);
    CHECK_EQ_U64(test, itemsim_kit_apply(&no_one_rel), ITEMSIM_E_BAD_FACT);
    CHECK(test, !itemsim_kit_runner.state.meta[0].one_person);
    CHECK(test, !itemsim_kit_runner.state.meta[0].live_for_one);
}

CTEST_SUITE("itemsim_last",
            {"r21_a_month_of_silence_sends_nothing_to_others", t_r21_a_month_of_silence_sends_nothing_to_others},
            {"last_group_cases_hold", t_last_group_cases_hold},
            {"incident_cannot_close_without_guard", t_incident_cannot_close_without_guard},
            {"stale_approval_and_one_person_refused", t_stale_approval_and_one_person_refused})
