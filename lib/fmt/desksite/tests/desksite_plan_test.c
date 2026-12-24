#include "ctest/ctest.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"

static desksite_t plan_site;
static deskplan_t plan_plan;
static desksite_fixture_t plan_site_room;
static desksite_fixture_t plan_plan_room;

static void desksite_judge(ctest_t *test, core_str_t site, core_str_t plan, desksite_finding_t want) {
    desksite_error_t site_err = {DESKSITE_OK, 0};
    deskplan_error_t plan_err = {DESKPLAN_OK, 0, 0};
    desksite_finding_t got = {DESKSITE_BAD_ARG, 99};
    CHECK_EQ_U64(test, desksite_parse(site, &plan_site, &site_err), DESKSITE_OK);
    CHECK_EQ_U64(test, deskplan_parse(plan, &plan_plan, &plan_err), DESKPLAN_OK);
    CHECK_EQ_U64(test, desksite_check_plan(&plan_site, &plan_plan, &got), want.reason);
    CHECK_EQ_U64(test, got.reason, want.reason);
    CHECK_EQ_U64(test, got.place, want.place);
}

static void desksite_change_plan(ctest_t *test, const char *from, const char *into, desksite_finding_t want) {
    core_str_t plan = desksite_fixture_swap(&plan_plan_room, core_str_from_cstr(desksite_plan_text), from, into);
    CHECK(test, plan.len > 0);
    desksite_judge(test, desksite_fixture_example(), plan, want);
}

static void desksite_change_site(ctest_t *test, const char *from, const char *into, desksite_finding_t want) {
    core_str_t site = desksite_fixture_swap(&plan_site_room, desksite_fixture_example(), from, into);
    CHECK(test, site.len > 0);
    desksite_judge(test, site, core_str_from_cstr(desksite_plan_text), want);
}

static void desksite_test_fitting_plan(ctest_t *test) {
    desksite_judge(test, desksite_fixture_example(), core_str_from_cstr(desksite_plan_text),
                   (desksite_finding_t){DESKSITE_OK, 0});
}

static void desksite_test_hosts_come_from_the_description(ctest_t *test) {
    desksite_change_plan(test, "host *.media.test.example", "host other.test.example",
                         (desksite_finding_t){DESKSITE_PLAN_HOST, 1});
    desksite_change_plan(test, "host *.media.test.example", "host *.test.example",
                         (desksite_finding_t){DESKSITE_PLAN_HOST, 1});
    desksite_change_plan(test, "host *.media.test.example", "host cdn.media.test.example",
                         (desksite_finding_t){DESKSITE_OK, 0});
    desksite_change_plan(test, "player.test.example", "film.test.example", (desksite_finding_t){DESKSITE_PLAN_HOST, 2});
}

static void desksite_test_start_is_on_the_site_itself(ctest_t *test) {
    desksite_change_plan(test, "start https://form.test.example/new", "start https://form.test.example/account",
                         (desksite_finding_t){DESKSITE_PLAN_START, 0});
    desksite_change_site(test, "host \"form.test.example\" site \"our own test form\"\n",
                         "host \"form.test.example\" data \"files\"\nhost \"own.test.example\" site \"own\"\n",
                         (desksite_finding_t){DESKSITE_PLAN_START, 0});
}

static void desksite_test_screens_stay_inside(ctest_t *test) {
    desksite_change_plan(test, "screen live /event/show/", "screen live /events/", (desksite_finding_t){DESKSITE_PLAN_PATH, 1});
    desksite_change_plan(test, "screen live /event/show/", "screen live /event/1", (desksite_finding_t){DESKSITE_OK, 0});
    desksite_change_plan(test, "screen live /event/show/", "screen live /event/delete/1",
                         (desksite_finding_t){DESKSITE_PLAN_PATH, 1});
    desksite_change_plan(test, "screen live /event/show/", "screen live /Event/Delete",
                         (desksite_finding_t){DESKSITE_PLAN_PATH, 1});
}

static void desksite_test_a_wide_screen_may_not_hold_a_never_path(ctest_t *test) {
    desksite_finding_t want = {DESKSITE_PLAN_PATH, 1};
    desksite_change_plan(test, "screen live /event/show/", "screen live /event/", want);
    desksite_change_site(test, "never /event/close\n", "never /event/show/all\n", want);
    desksite_change_site(test, "never /event/close\n", "never /event/Show/all/\n", want);
}

static void desksite_test_forbidden_names_agree(ctest_t *test) {
    desksite_change_site(test, "forbidden \"Delete\"\n", "", (desksite_finding_t){DESKSITE_PLAN_FORBIDDEN, 0});
    desksite_change_site(test, "\"Pay now\"", "\"publish\"", (desksite_finding_t){DESKSITE_PLAN_FORBIDDEN, 4});
    desksite_change_site(test, "\"Pay now\"", "\"CATEGORY\"", (desksite_finding_t){DESKSITE_PLAN_FORBIDDEN, 3});
    desksite_change_site(test, "\"Pay now\"", "\"party\"", (desksite_finding_t){DESKSITE_PLAN_FORBIDDEN, 3});
    desksite_change_site(test, "\"Pay now\"", "\"Title\"", (desksite_finding_t){DESKSITE_PLAN_FORBIDDEN, 2});
}

static void desksite_test_a_form_must_keep_the_focus(ctest_t *test) {
    desksite_finding_t want = {DESKSITE_PLAN_FORM, 1};
    desksite_change_site(test, "form /new stays\n", "form /new moves\n", want);
    desksite_change_site(test, "form /new stays\n", "form /new unknown\n", want);
    desksite_change_site(test, "form /new stays\n", "", want);
    desksite_change_plan(test, "step open form 8000\nstep type", "step wait 1\nstep type", (desksite_finding_t){DESKSITE_OK, 0});
    desksite_change_plan(test, "step type title title\n", "step key Tab\nstep type title title\n",
                         (desksite_finding_t){DESKSITE_OK, 0});
}

static void desksite_test_arguments(ctest_t *test) {
    desksite_finding_t finding = {DESKSITE_OK, 9};
    desksite_test_fitting_plan(test);
    CHECK_EQ_U64(test, desksite_check_plan(&plan_site, &plan_plan, NULL), DESKSITE_BAD_ARG);
    CHECK_EQ_U64(test, desksite_check_plan(NULL, &plan_plan, &finding), DESKSITE_BAD_ARG);
    CHECK_EQ_U64(test, finding.reason, DESKSITE_BAD_ARG);
    CHECK_EQ_U64(test, desksite_check_plan(&plan_site, NULL, &finding), DESKSITE_BAD_ARG);
    plan_site.format_ver = 0;
    CHECK_EQ_U64(test, desksite_check_plan(&plan_site, &plan_plan, &finding), DESKSITE_BAD_ARG);
}

CTEST_SUITE("desksite_plan",
            {"fitting_plan", desksite_test_fitting_plan},
            {"hosts_come_from_the_description", desksite_test_hosts_come_from_the_description},
            {"start_is_on_the_site_itself", desksite_test_start_is_on_the_site_itself},
            {"screens_stay_inside", desksite_test_screens_stay_inside},
            {"a_wide_screen_may_not_hold_a_never_path", desksite_test_a_wide_screen_may_not_hold_a_never_path},
            {"forbidden_names_agree", desksite_test_forbidden_names_agree},
            {"a_form_must_keep_the_focus", desksite_test_a_form_must_keep_the_focus},
            {"arguments", desksite_test_arguments})
