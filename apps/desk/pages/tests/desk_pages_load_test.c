#include <string.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "ctest/ctest.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"
#include "systems/desk/work/run_rules/run_rules.h"

enum { PAGES_LINKS = DESKPLAN_CONTROLS_MAX - 2 };

static desk_pages_plan pages_loaded;
static desk_pages_error pages_error;
static desksite_fixture_t pages_room;
static _Alignas(8) unsigned char pages_bytes[DESK_PAGES_EVENT_MOST];

static bool pages_refused(core_str_t plan_text, core_str_t site_text, desk_pages_where where) {
    bool taken = desk_pages_load(&pages_loaded, plan_text, site_text, &pages_error);
    return !taken && !pages_loaded.ready && pages_error.where == where && desk_pages_event(&pages_loaded, pages_bytes) == 0u;
}

static void t_a_good_pair_becomes_an_event(ctest_t *test) {
    work_page_plan_loaded header;
    work_page_step only;
    CHECK(test, desk_pages_look(&pages_loaded));
    uint32_t len = desk_pages_event(&pages_loaded, pages_bytes);
    CHECK_EQ_U64(test, len, WORK_PAGE_PLAN_LOADED_BYTES + WORK_PAGE_STEP_BYTES);
    memcpy(&header, pages_bytes, sizeof header);
    memcpy(&only, pages_bytes + sizeof header, sizeof only);
    CHECK(test, run_page_plan_ok(&header, (ev_bytes){.bytes = pages_bytes + sizeof header, .len = WORK_PAGE_STEP_BYTES}));
    CHECK_EQ_U64(test, header.job, WORK_PAGE_JOB_CHECK_LIVE);
    CHECK_EQ_U64(test, header.screen_controls[0], 1u);
    CHECK_EQ_U64(test, header.screen_controls[1], 9u);
    CHECK_EQ_U64(test, only.kind, WORK_PAGE_STEP_OPEN);
    CHECK_EQ_U64(test, only.screen, 1u);
    CHECK_EQ_U64(test, only.wait_ms, 9000u);
}

static bool pages_marked(void) {
    work_page_plan_loaded header = {.own_test = 9u};
    if (desk_pages_event(&pages_loaded, pages_bytes) == 0u) {
        return false;
    }
    memcpy(&header, pages_bytes, sizeof header);
    return header.own_test == 1u;
}

static bool pages_marked_with(const char *host_line) {
    core_str_t site = desksite_fixture_swap(&pages_room, desksite_fixture_example(), "refuse \"ads", host_line);
    return desk_pages_load(&pages_loaded, core_str_from_cstr(desk_pages_look_text), site, &pages_error) && pages_marked();
}

static void t_only_a_pair_of_test_hosts_is_marked(ctest_t *test) {
    CHECK(test, desk_pages_look(&pages_loaded));
    CHECK(test, pages_marked());
    CHECK(test, pages_marked_with("host \"fonts.test.example\" font \"letters\"\nrefuse \"ads"));
    CHECK(test, !pages_marked_with("host \"fonts.other.example\" font \"letters\"\nrefuse \"ads"));
    CHECK_EQ_I64(test, pages_error.where, DESK_PAGES_GOOD);
    CHECK(test, !pages_marked_with("host \"xtest.example\" font \"letters\"\nrefuse \"ads"));
    CHECK_EQ_I64(test, pages_error.where, DESK_PAGES_GOOD);
}

static void pages_rename(char *name, size_t len) {
    memset(name, 'x', len);
}

static void t_every_host_of_the_plan_counts_too(ctest_t *test) {
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_rename(pages_loaded.plan.start.host, pages_loaded.plan.start.host_len);
    CHECK(test, !desk_pages_own_test(&pages_loaded));
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_rename(pages_loaded.plan.hosts[0].pattern, pages_loaded.plan.hosts[0].len);
    CHECK(test, !desk_pages_own_test(&pages_loaded));
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_rename(pages_loaded.plan.frame_hosts[0].pattern, pages_loaded.plan.frame_hosts[0].len);
    CHECK(test, !desk_pages_own_test(&pages_loaded));
}

static void t_an_empty_list_of_hosts_is_not_marked(ctest_t *test) {
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_loaded.plan.host_count = 0u;
    CHECK(test, !desk_pages_own_test(&pages_loaded));
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_loaded.site.host_count = 0u;
    CHECK(test, !desk_pages_own_test(&pages_loaded));
    CHECK(test, desk_pages_look(&pages_loaded));
    pages_loaded.ready = false;
    CHECK(test, !desk_pages_own_test(&pages_loaded));
}

static void t_a_step_carries_its_place_and_its_field(ctest_t *test) {
    work_page_step typed;
    CHECK(test, desk_pages_load(&pages_loaded, core_str_from_cstr(desksite_plan_text), desksite_fixture_example(), &pages_error));
    CHECK(test, desk_pages_event(&pages_loaded, pages_bytes) > 0u);
    memcpy(&typed, pages_bytes + WORK_PAGE_PLAN_LOADED_BYTES + WORK_PAGE_STEP_BYTES, sizeof typed);
    CHECK_EQ_U64(test, typed.kind, WORK_PAGE_STEP_TYPE);
    CHECK_EQ_U64(test, typed.control, 0u);
    CHECK_EQ_U64(test, typed.field, 1u);
    CHECK_EQ_U64(test, typed.screen, 0u);
}

static void t_a_refusal_is_a_place_a_number_and_a_line(ctest_t *test) {
    core_str_t site = desksite_fixture_example();
    core_str_t plan = core_str_from_cstr(desk_pages_look_text);
    CHECK(test, pages_refused(desksite_fixture_swap(&pages_room, plan, "step open event 9000", "step open other 9000"), site,
                              DESK_PAGES_PLAN_REFUSED));
    CHECK_EQ_U64(test, pages_error.reason, DESKPLAN_REFUSED_REF);
    CHECK_EQ_U64(test, pages_error.line, 17u);
    CHECK(test, pages_refused(plan, desksite_fixture_swap(&pages_room, site, "path /pay", "road /pay"), DESK_PAGES_SITE_REFUSED));
    CHECK_EQ_U64(test, pages_error.line, 8u);
    CHECK(test, pages_refused(plan, desksite_fixture_swap(&pages_room, site, "path /event/\n", "path /event/show/one\n"), DESK_PAGES_NOT_OF_SITE));
    CHECK_EQ_U64(test, pages_error.reason, DESKSITE_PLAN_PATH);
}

static void t_a_step_on_a_screen_without_a_control_is_refused(ctest_t *test) {
    core_str_t site = desksite_fixture_example();
    core_str_t plan = desksite_fixture_swap(&pages_room, core_str_from_cstr(desk_pages_look_text), "step open event 9000\nreadback home title\n",
                                            "screen bare /event/show/one\nstep open bare 9000\nreadback home title\nreadback event title\n");
    CHECK(test, pages_refused(plan, site, DESK_PAGES_EMPTY_SCREEN));
    CHECK_EQ_U64(test, pages_error.reason, 1u);
}

static const char pages_order_text[] =
    "deskplan local_form create 2\nhost form.test.example\nstart https://form.test.example/new\nsigned_in text \"Signed in\"\n"
    "control title entry \"Title\"\ncontrol go_on link \"Go on\"\ncontrol picture button \"Add picture\"\ncontrol publish button \"Publish\"\n"
    "screen form /new title go_on picture publish\n"
    "step open form 8000\nstep type title title\n"
    "compare title title\ngate publish form 15000\nreadback form title\n";

static core_str_t pages_order_with(const char *steps) {
    return desksite_fixture_swap(&pages_room, core_str_from_cstr(pages_order_text), "step open form 8000\nstep type title title\n", steps);
}

static bool pages_order_refused(const char *steps, desk_pages_where where, uint32_t step) {
    return pages_refused(pages_order_with(steps), desksite_fixture_example(), where) && pages_error.reason == step && pages_error.line == 0u;
}

static void t_the_run_begins_where_the_plan_starts(ctest_t *test) {
    core_str_t site = desksite_fixture_example();
    core_str_t plan = core_str_from_cstr(desk_pages_look_text);
    CHECK(test, pages_refused(desksite_fixture_swap(&pages_room, plan, "/event/show/one", "/home"), site, DESK_PAGES_START_ELSEWHERE));
    CHECK_EQ_U64(test, pages_error.reason, 1u);
    CHECK(test, pages_order_refused("step click go_on\nstep open form 8000\nstep type title title\n",
                                    DESK_PAGES_START_ELSEWHERE, 1u));
}

static void pages_put_link(core_buf_t *out, const char *text, uint32_t link, const char *rest) {
    core_buf_put_str(out, core_str_from_cstr(text));
    core_buf_put_u64(out, link);
    core_buf_put_str(out, core_str_from_cstr(rest));
}

static void pages_many_links(core_buf_t *out, const char *steps) {
    core_buf_put_str(out, core_str_from_cstr("deskplan local_form create 2\nhost form.test.example\nstart https://form.test.example/new\n"
                                             "signed_in text \"Signed in\"\ncontrol title entry \"Title\"\ncontrol publish button \"Publish\"\n"));
    for (uint32_t link = 0u; link < PAGES_LINKS; link++) {
        pages_put_link(out, "control go_", link, " link \"Go ");
        pages_put_link(out, "", link, "\"\n");
    }
    core_buf_put_str(out, core_str_from_cstr("screen form /new title publish"));
    for (uint32_t link = 0u; link < PAGES_LINKS; link++) {
        pages_put_link(out, " go_", link, "");
    }
    core_buf_put_str(out, core_str_from_cstr("\n"));
    core_buf_put_str(out, core_str_from_cstr(steps));
    core_buf_put_str(out, core_str_from_cstr("step type title title\ncompare title title\ngate publish form 15000\nreadback form title\n"));
}

static core_str_t pages_many_text(core_buf_t *out, const char *steps) {
    static char text[DESKPLAN_FILE_MAX];
    if (!core_buf_init(out, text, sizeof text)) {
        return (core_str_t){NULL, 0};
    }
    pages_many_links(out, steps);
    return core_buf_overflow(out) ? (core_str_t){NULL, 0} : core_buf_str(out);
}

static void t_a_first_click_is_not_read_as_a_page(ctest_t *test) {
    core_buf_t out;
    core_str_t good = pages_many_text(&out, "step open form 8000\nstep click go_61\n");
    CHECK(test, desk_pages_load(&pages_loaded, good, desksite_fixture_example(), &pages_error));
    core_str_t bad = pages_many_text(&out, "step click go_61\nstep open form 8000\n");
    CHECK(test, pages_refused(bad, desksite_fixture_example(), DESK_PAGES_START_ELSEWHERE));
    CHECK_EQ_U64(test, pages_error.reason, 1u);
}

static void t_a_later_page_needs_a_click_before_it(ctest_t *test) {
    CHECK(test, pages_order_refused("step open form 8000\nstep open form 8000\nstep type title title\n",
                                    DESK_PAGES_OPEN_WITHOUT_CLICK, 2u));
    core_str_t good = pages_order_with("step open form 8000\nstep upload picture image_1 \"Choose\"\nstep click go_on\nstep open form 8000\n"
                                       "step type title title\n");
    CHECK(test, desk_pages_load(&pages_loaded, good, desksite_fixture_example(), &pages_error));
}

static void t_nothing_leaves_the_page_after_typing(ctest_t *test) {
    CHECK(test, pages_order_refused("step open form 8000\nstep type title title\nstep click go_on\nstep open form 8000\n",
                                    DESK_PAGES_LEFT_AFTER_TYPING, 4u));
    CHECK(test, pages_order_refused("step open form 8000\nstep type title title\nstep upload picture image_1 \"Choose\"\n",
                                    DESK_PAGES_LEFT_AFTER_TYPING, 3u));
}

static void t_another_byte_is_another_hash(ctest_t *test) {
    static desk_pages_plan other;
    CHECK(test, desk_pages_look(&pages_loaded));
    CHECK(test, desk_pages_load(&other, core_str_from_cstr(desk_pages_look_text),
                                desksite_fixture_swap(&pages_room, desksite_fixture_example(), "our own", "one own"), &pages_error));
    CHECK_EQ_MEM(test, other.plan_hash, WORK_HASH_BYTES, pages_loaded.plan_hash, WORK_HASH_BYTES);
    CHECK(test, memcmp(other.site_hash, pages_loaded.site_hash, WORK_HASH_BYTES) != 0);
}

CTEST_SUITE("desk_pages_load",
            {"a_good_pair_becomes_an_event", t_a_good_pair_becomes_an_event},
            {"only_a_pair_of_test_hosts_is_marked", t_only_a_pair_of_test_hosts_is_marked},
            {"every_host_of_the_plan_counts_too", t_every_host_of_the_plan_counts_too},
            {"an_empty_list_of_hosts_is_not_marked", t_an_empty_list_of_hosts_is_not_marked},
            {"a_step_carries_its_place_and_its_field", t_a_step_carries_its_place_and_its_field},
            {"a_refusal_is_a_place_a_number_and_a_line", t_a_refusal_is_a_place_a_number_and_a_line},
            {"a_step_on_a_screen_without_a_control_is_refused", t_a_step_on_a_screen_without_a_control_is_refused},
            {"the_run_begins_where_the_plan_starts", t_the_run_begins_where_the_plan_starts},
            {"a_first_click_is_not_read_as_a_page", t_a_first_click_is_not_read_as_a_page},
            {"a_later_page_needs_a_click_before_it", t_a_later_page_needs_a_click_before_it},
            {"nothing_leaves_the_page_after_typing", t_nothing_leaves_the_page_after_typing},
            {"another_byte_is_another_hash", t_another_byte_is_another_hash}
)
