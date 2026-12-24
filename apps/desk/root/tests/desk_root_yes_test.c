#include <string.h>

#include "apps/desk/root/tests/desk_root_pages_kit.h"
#include "ctest/ctest.h"

enum { YES_CONTENT = 9, YES_WALK = 60, YES_NO_STATE = 255 };

static const char yes_plan[] =
    "deskplan local_form prepare 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
    "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\ncontrol marker_next button \"MarkerNext\"\n"
    "control marker_pay button \"MarkerPay\"\nforbidden \"MarkerPay\"\n"
    "screen marker_screen /marker-path marker_control marker_next marker_pay\nstep open marker_screen 8000\nstep click marker_next\n"
    "money marker_total text \"MarkerTotal\"\nmoney limit approved\n";

static const char yes_controls[] =
    "{\"role\":\"text\",\"name\":\"MarkerSignedIn\",\"box\":[10,10,80,20]}\n"
    "{\"role\":\"entry\",\"name\":\"MarkerText\",\"box\":[10,60,200,30]}\n"
    "{\"role\":\"button\",\"name\":\"MarkerPay\",\"box\":[300,120,120,20],\"enabled\":true}\n"
    "{\"role\":\"button\",\"name\":\"MarkerNext\",\"box\":[10,120,120,20],\"enabled\":true";

static const char yes_address[] = "https://marker-host.test.example/marker-path";
static const char yes_site[] =
    "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\npath /marker-path\n"
    "forbidden \"MarkerPay\"\nform /marker-path stays\n";
static const pages_files yes_files = {yes_plan, yes_site, yes_plan};
static char yes_page[1024];

static bool yes_say(const char *address) {
    bool at_point = strstr(readsim_last_question(&pages_reader), " at ") != NULL;
    core_buf_t out;
    memset(yes_page, 0, sizeof yes_page);
    if (!core_buf_init(&out, yes_page, sizeof yes_page)) return false;
    core_buf_put_str(&out, core_str_from_cstr(",\"url\":\""));
    core_buf_put_str(&out, core_str_from_cstr(address));
    core_buf_put_str(&out, core_str_from_cstr("\",\"items\":4}\n"));
    core_buf_put_str(&out, core_str_from_cstr(yes_controls));
    core_buf_put_str(&out, core_str_from_cstr(at_point ? ",\"hit\":true}\n{\"end\":4}\n" : "}\n{\"end\":4}\n"));
    return pages_answer(at_point ? ",\"at\":[70,130]" : "", yes_page);
}

static bool yes_walk(uint8_t page_state, const char *address) {
    uint32_t answered = 0u;
    for (uint32_t turn = 0u; turn < YES_WALK && pages_state()->active != 0u && pages_state()->page_state != page_state; turn++) {
        uint32_t number = 0u;
        bool asked = readsim_asked(&pages_reader, &number) != 0u && number != answered;
        answered = number;
        if (asked ? !yes_say(address) : !pages_turns(5u, 100u)) return false;
    }
    return true;
}

static bool yes_order_for(uint8_t kind, uint8_t plan_change) {
    desk_ctl_request_spec spec = {.site_name = core_str_from_cstr("local_form"), .kind = kind};
    memcpy(spec.plan_hash, pages_plan_hash, sizeof spec.plan_hash);
    spec.plan_hash[0] ^= plan_change;
    memset(spec.text_hash, YES_CONTENT, sizeof spec.text_hash);
    return pages_order(&spec) && pages_markers_in_status() == 0u;
}

static bool yes_give(void) {
    return pages_begin(&yes_files) && yes_order_for(DESK_CTL_REQ_YES, 0u) && pages_count(WORK_RUN_YES_SET) == 1u;
}

static uint32_t yes_clicks(void) {
    return desk_kit_count_qmp_substr(&pages_kit, "\"button\":\"left\",\"down\":true");
}

static bool yes_run_begins(void) {
    return yes_give() && pages_want_content(YES_CONTENT) && pages_state()->active == 1u && pages_until(WORK_PAGE_STATE_LOADING);
}

static void t_a_given_yes_opens_and_clicks_once(ctest_t *test) {
    CHECK(test, yes_run_begins());
    CHECK(test, pages_status_has("last_control_command=yes\n"));
    CHECK(test, pages_status_has("last_control_outcome=given\n"));
    CHECK_EQ_U64(test, yes_clicks(), 1);
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("run_yes=in_use\nrun_yes_way=command_on_the_host\nrun_yes_person="));
    CHECK(test, yes_walk(YES_NO_STATE, yes_address));
    CHECK_EQ_U64(test, yes_clicks(), 2);
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 0);
    CHECK_EQ_U64(test, pages_count(WORK_YES_ANSWERED), 2);
    CHECK_EQ_U64(test, pages_markers_in_log(), 0);
}

static bool yes_refused(void) {
    return pages_state()->active == 0u && pages_count(WORK_REJECTED) == 1u && pages_count(WORK_PAGE_LINK_WANTED) == 0u && yes_clicks() == 0u;
}

static void t_without_the_right_yes_nothing_begins(ctest_t *test) {
    CHECK(test, pages_begin(&yes_files));
    CHECK(test, pages_command(DESK_CTL_REQ_LOOK));
    CHECK(test, pages_want_content(YES_CONTENT));
    CHECK(test, yes_refused());
    CHECK(test, yes_give());
    CHECK(test, pages_want_content(YES_CONTENT + 1));
    CHECK(test, yes_refused());
    CHECK(test, yes_give());
    CHECK(test, yes_order_for(DESK_CTL_REQ_NOYES, 0u));
    CHECK(test, pages_status_has("last_control_outcome=taken_back\n"));
    CHECK(test, pages_want_content(YES_CONTENT));
    CHECK(test, yes_refused());
}

static void t_a_yes_for_another_plan_is_refused(ctest_t *test) {
    CHECK(test, pages_begin(&yes_files));
    CHECK(test, yes_order_for(DESK_CTL_REQ_YES, 1u));
    CHECK(test, pages_status_has("last_control_reason=other_page_plan\n"));
    CHECK_EQ_U64(test, pages_count(WORK_RUN_YES_SET), 0);
}

static void t_a_taken_back_yes_stops_the_run(ctest_t *test) {
    CHECK(test, yes_run_begins());
    CHECK(test, yes_order_for(DESK_CTL_REQ_NOYES, 0u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
    CHECK_EQ_U64(test, yes_clicks(), 1);
    CHECK(test, pages_status_has("run_yes=taken_back\n"));
}

static void t_our_page_that_leads_elsewhere_gets_no_click(ctest_t *test) {
    static const char *const others[] = {"https://marker-host.example/marker-path", "https://marker-host.test.example.other.example/marker-path",
                                         "https://marker-host.test.example/login"};
    for (uint32_t idx = 0u; idx < sizeof others / sizeof others[0]; idx++) {
        CHECK(test, yes_run_begins());
        CHECK(test, yes_walk(YES_NO_STATE, others[idx]));
        CHECK_EQ_U64(test, pages_state()->active, 0);
        CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
        CHECK_EQ_U64(test, yes_clicks(), 1);
    }
}

static void t_a_page_that_moves_on_before_the_click_gets_none(ctest_t *test) {
    CHECK(test, yes_run_begins());
    CHECK(test, yes_walk(WORK_PAGE_STATE_SPOT_AGAIN, yes_address));
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_SPOT_AGAIN);
    CHECK(test, yes_walk(YES_NO_STATE, "https://marker-host.example/marker-path"));
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
    CHECK_EQ_U64(test, yes_clicks(), 1);
}

static bool yes_other_host(const char *plan, const char *site) {
    pages_files files = {plan, site, plan};
    return pages_begin(&files) && pages_state()->has_plan == 1u && yes_order_for(DESK_CTL_REQ_YES, 0u) &&
           pages_status_has("last_control_reason=not_our_test_pages\n") && pages_count(WORK_RUN_YES_SET) == 0u;
}

static void t_the_host_says_yes_for_our_own_pages_only(ctest_t *test) {
    static const char named_test[] =
        "deskplan local_form check_live 2\nhost marker-test.example\nstart https://marker-test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\nscreen marker_screen /marker-path marker_control\n"
        "step open marker_screen 8000\nreadback marker_screen marker_control\n";
    static const char named_test_site[] =
        "desksite local_form 1\nhost \"marker-test.example\" site \"our own test page\"\npath /marker-path\nform /marker-path stays\n";
    static const char longer[] =
        "deskplan local_form check_live 2\nhost marker-host.test.example.other.example\n"
        "start https://marker-host.test.example.other.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\nscreen marker_screen /marker-path marker_control\n"
        "step open marker_screen 8000\nreadback marker_screen marker_control\n";
    static const char longer_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example.other.example\" site \"our own test page\"\npath /marker-path\n"
        "form /marker-path stays\n";
    CHECK(test, yes_other_host(named_test, named_test_site));
    CHECK(test, yes_other_host(longer, longer_site));
}

CTEST_SUITE("desk_root_yes",
            {"a_given_yes_opens_and_clicks_once", t_a_given_yes_opens_and_clicks_once},
            {"without_the_right_yes_nothing_begins", t_without_the_right_yes_nothing_begins},
            {"a_yes_for_another_plan_is_refused", t_a_yes_for_another_plan_is_refused},
            {"a_taken_back_yes_stops_the_run", t_a_taken_back_yes_stops_the_run},
            {"our_page_that_leads_elsewhere_gets_no_click", t_our_page_that_leads_elsewhere_gets_no_click},
            {"a_page_that_moves_on_before_the_click_gets_none", t_a_page_that_moves_on_before_the_click_gets_none},
            {"the_host_says_yes_for_our_own_pages_only", t_the_host_says_yes_for_our_own_pages_only})
