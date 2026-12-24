#include <string.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "ctest/ctest.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"
#include "systems/desk/work/run_rules/run_rules.h"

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
    work_page_step second;
    CHECK(test, desk_pages_look(&pages_loaded));
    uint32_t len = desk_pages_event(&pages_loaded, pages_bytes);
    CHECK_EQ_U64(test, len, WORK_PAGE_PLAN_LOADED_BYTES + 2u * WORK_PAGE_STEP_BYTES);
    memcpy(&header, pages_bytes, sizeof header);
    memcpy(&second, pages_bytes + sizeof header + sizeof second, sizeof second);
    CHECK(test, run_page_plan_ok(&header, (ev_bytes){.bytes = pages_bytes + sizeof header, .len = 2u * WORK_PAGE_STEP_BYTES}));
    CHECK_EQ_U64(test, header.job, WORK_PAGE_JOB_CHECK_SIGNED_IN);
    CHECK_EQ_U64(test, header.screen_controls[0], 1u);
    CHECK_EQ_U64(test, header.screen_controls[1], 9u);
    CHECK_EQ_U64(test, second.kind, WORK_PAGE_STEP_OPEN);
    CHECK_EQ_U64(test, second.screen, 1u);
    CHECK_EQ_U64(test, second.wait_ms, 9000u);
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
    CHECK_EQ_U64(test, pages_error.line, 18u);
    CHECK(test, pages_refused(plan, desksite_fixture_swap(&pages_room, site, "path /pay", "road /pay"), DESK_PAGES_SITE_REFUSED));
    CHECK_EQ_U64(test, pages_error.line, 8u);
    CHECK(test, pages_refused(plan, desksite_fixture_swap(&pages_room, site, "path /event/\n", ""), DESK_PAGES_NOT_OF_SITE));
    CHECK_EQ_U64(test, pages_error.reason, DESKSITE_PLAN_PATH);
}

static void t_a_step_on_a_screen_without_a_control_is_refused(ctest_t *test) {
    core_str_t site = desksite_fixture_example();
    core_str_t plan = desksite_fixture_swap(&pages_room, core_str_from_cstr(desk_pages_look_text), "step open home 8000\n",
                                            "screen bare /event/bare\nstep open home 8000\nstep open bare 9000\n");
    CHECK(test, pages_refused(plan, site, DESK_PAGES_EMPTY_SCREEN));
    CHECK_EQ_U64(test, pages_error.reason, 2u);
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
            {"a_step_carries_its_place_and_its_field", t_a_step_carries_its_place_and_its_field},
            {"a_refusal_is_a_place_a_number_and_a_line", t_a_refusal_is_a_place_a_number_and_a_line},
            {"a_step_on_a_screen_without_a_control_is_refused", t_a_step_on_a_screen_without_a_control_is_refused},
            {"another_byte_is_another_hash", t_another_byte_is_another_hash}
)
