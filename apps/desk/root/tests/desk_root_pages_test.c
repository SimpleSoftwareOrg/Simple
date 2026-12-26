#include <string.h>

#include "apps/desk/root/tests/desk_root_pages_kit.h"
#include "ctest/ctest.h"

static bool pages_refused_with(const pages_files *files, const char *reason) {
    return pages_begin(files) && strcmp(pages_kit.ctl.settings_error_reason, reason) == 0 && pages_state()->has_plan == 0u &&
           pages_markers_in_status() == 0u && pages_markers_in_log() == 0u;
}

static void t_a_page_run_goes_through_the_whole_program(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_want());
    CHECK(test, pages_until(WORK_PAGE_STATE_LOADING));
    CHECK(test, pages_show());
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_LOOK_PAUSE);
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_LOOK);
    CHECK(test, pages_show());
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 0);
}

static void t_the_log_holds_no_name_and_no_text(ctest_t *test) {
    static const unsigned char wiped[PAGEREAD_WANTED_MOST];
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK(test, pages_until(WORK_PAGE_STATE_LOADING));
    CHECK(test, desk_kit_has_bytes(readsim_last_question(&pages_reader), strlen(readsim_last_question(&pages_reader)), "read "));
    CHECK(test, pages_show());
    CHECK(test, desk_kit_scan_events_raw(&pages_kit, pages_plan_hash, WORK_HASH_BYTES));
    CHECK_EQ_MEM(test, pages_kit.memory.pages.reader.filled.bytes, sizeof wiped, wiped, sizeof wiped);
    CHECK_EQ_U64(test, pages_markers_in_log(), 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
}

static void t_an_error_quotes_nothing(ctest_t *test) {
    static const char bad_plan[] = "deskplan local_form check_signed_in 2\nhost marker-host.test.example\nMarkerText\n";
    static const char bad_site[] = "desksite local_form 1\nMarkerReason\n";
    static const char other_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\npath /other\nform /other stays\n";
    pages_files files = {bad_plan, pages_site, bad_plan};
    CHECK(test, pages_refused_with(&files, "bad_page_plan:2"));
    CHECK_EQ_U64(test, pages_kit.ctl.settings_error_line, 3);
    files = (pages_files){pages_plan, bad_site, pages_plan};
    CHECK(test, pages_refused_with(&files, "bad_page_site:3"));
    CHECK_EQ_U64(test, pages_kit.ctl.settings_error_line, 2);
    files = (pages_files){pages_plan, other_site, pages_plan};
    CHECK(test, pages_refused_with(&files, "page_plan_not_of_site:17"));
    files = (pages_files){pages_plan, pages_site, bad_plan};
    CHECK(test, pages_refused_with(&files, "page_plan_hash_mismatch"));
}

static void t_a_plan_is_loaded_once(ctest_t *test) {
    CHECK(test, pages_begin(&pages_good));
    uint32_t before = pages_count(WORK_PAGE_PLAN_LOADED);
    CHECK_EQ_U64(test, before, 1);
    CHECK(test, pages_turns(20u, 1000u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_PLAN_LOADED), before);
}

static void t_a_step_without_a_control_loads_nothing(ctest_t *test) {
    static const char bare_plan[] =
        "deskplan local_form check_live 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\n"
        "screen marker_screen /marker-path marker_control\nscreen marker_bare /marker-path\n"
        "step open marker_bare 8000\nreadback marker_screen marker_control\n";
    pages_files files = {bare_plan, pages_site, bare_plan};
    CHECK(test, pages_refused_with(&files, "page_step_without_control:1"));
    CHECK(test, pages_turns(20u, 1000u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_PLAN_LOADED), 0);
}

static void t_a_clear_is_refused_while_a_page_run_goes_on(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_CLEAR));
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK_EQ_U64(test, pages_count(WORK_SITE_CLEARED), 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, strstr(pages_status, "last_clear_outcome=refused") != NULL);
    CHECK(test, strstr(pages_status, "last_clear_reason=run_active") != NULL);
}

static void t_another_description_stops_the_run(ctest_t *test) {
    static const char next_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason two\"\npath /marker-path\n"
        "form /marker-path stays\n";
    pages_files files = {pages_plan, next_site, pages_plan};
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_write(&files));
    pages_kit.stat_rows[0].info.mtime_sec = 2;
    CHECK(test, pages_turns(60u, 100u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
}

static bool pages_asked_nothing(void) {
    uint32_t number = 0u;
    return pages_state()->active == 0u && readsim_asked(&pages_reader, &number) == 0u && pages_count(WORK_PAGE_ASKED) == 0u;
}

static void t_a_site_is_looked_at_only_after_a_person_released_it(ctest_t *test) {
    CHECK(test, pages_begin(&pages_good));
    CHECK(test, pages_want());
    CHECK(test, pages_asked_nothing());
    CHECK_EQ_U64(test, pages_count(WORK_REJECTED), 1);
    CHECK(test, pages_command(DESK_CTL_REQ_LOOK));
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_command=look\n"));
    CHECK(test, pages_status_has("last_control_outcome=released\n"));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_NOLOOK));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_outcome=taken_back\n"));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 2);
}

static void t_the_host_cannot_release_another_site(ctest_t *test) {
    static const char more_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\nhost \"xtest.example\" font \"MarkerReason\"\n"
        "path /marker-path\nform /marker-path stays\n";
    pages_files files = {pages_plan, more_site, pages_plan};
    CHECK(test, pages_begin(&files));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_LOOK));
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_outcome=refused\n"));
    CHECK(test, pages_status_has("last_control_reason=not_our_test_pages\n"));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 0);
    CHECK(test, pages_want());
    CHECK(test, pages_asked_nothing());
}

static bool pages_not_of_site(const pages_files *files) {
    return pages_begin(files) && pages_command(DESK_CTL_REQ_LOOK) && pages_markers_in_status() == 0u &&
           pages_status_has("last_control_reason=no_page_plan_of_site\n") && pages_count(WORK_SITE_LOOKING_SET) == 0u;
}

static void t_nothing_is_released_without_a_plan_of_the_site(ctest_t *test) {
    static const char other_plan[] =
        "deskplan other_form check_signed_in 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\n"
        "screen marker_screen /marker-path marker_control\nstep open marker_screen 8000\n";
    static const char other_site[] =
        "desksite other_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\npath /marker-path\nform /marker-path stays\n";
    pages_files files = {pages_plan, pages_site, NULL};
    CHECK(test, pages_not_of_site(&files));
    files = (pages_files){other_plan, other_site, other_plan};
    CHECK(test, pages_not_of_site(&files));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_NOLOOK));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 1);
}

static void t_a_restart_ends_the_run_and_asks_nothing(ctest_t *test) {
    uint32_t number = 0u;
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK(test, pages_until(WORK_PAGE_STATE_LOADING));
    CHECK(test, pages_restart());
    CHECK(test, pages_turns(50u, 1000u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
    CHECK_EQ_U64(test, readsim_asked(&pages_reader, &number), 0);
}

static void t_without_a_reader_no_plan_is_loaded(ctest_t *test) {
    CHECK(test, pages_begin_with(&pages_good, ""));
    CHECK(test, !pages_kit.memory.pages.ready);
    CHECK(test, strcmp(pages_kit.ctl.settings_error_reason, "page_plan_without_reader") == 0);
    CHECK_EQ_U64(test, pages_state()->has_plan, 0);
}

CTEST_SUITE("desk_root_pages",
            {"a_page_run_goes_through_the_whole_program", t_a_page_run_goes_through_the_whole_program},
            {"the_log_holds_no_name_and_no_text", t_the_log_holds_no_name_and_no_text},
            {"an_error_quotes_nothing", t_an_error_quotes_nothing},
            {"a_plan_is_loaded_once", t_a_plan_is_loaded_once},
            {"a_step_without_a_control_loads_nothing", t_a_step_without_a_control_loads_nothing},
            {"a_clear_is_refused_while_a_page_run_goes_on", t_a_clear_is_refused_while_a_page_run_goes_on},
            {"another_description_stops_the_run", t_another_description_stops_the_run},
            {"a_site_is_looked_at_only_after_a_person_released_it", t_a_site_is_looked_at_only_after_a_person_released_it},
            {"the_host_cannot_release_another_site", t_the_host_cannot_release_another_site},
            {"nothing_is_released_without_a_plan_of_the_site", t_nothing_is_released_without_a_plan_of_the_site},
            {"a_restart_ends_the_run_and_asks_nothing", t_a_restart_ends_the_run_and_asks_nothing},
            {"without_a_reader_no_plan_is_loaded", t_without_a_reader_no_plan_is_loaded})
