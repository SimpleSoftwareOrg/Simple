#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_house.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/club_screens.h"
#include "apps/club/app/club_posting.h"
#include "apps/club/app/club_trade.h"
#include "apps/club/app/tests/club_bench.h"
#include "lib/base/core/buf.h"
#include "lib/drv/rootslots/rootslots.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/system/front_system.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/system/venue_system.h"

static club_bench bench;
static evwire_report report;

static uint64_t larger(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t largest_input_bound(uint16_t system) {
    const ev_system *declared = club_application.systems[system];
    uint64_t bound = evplan_step_bound(&bench.plan, system, EV_KIND_STARTED, false);
    for (uint16_t index = 0; index < declared->input_count; index++) {
        bound = larger(bound, evplan_step_bound(&bench.plan, system, declared->inputs[index].kind, false));
    }
    return bound;
}

static uint64_t largest_bound(uint16_t system) {
    uint64_t bound = larger(largest_input_bound(system), evplan_step_bound(&bench.plan, system, EV_KIND_STEP_REFUSED, true));
    for (uint16_t index = 0; index < club_application.route_count; index++) {
        const ev_route *route = &club_application.routes[index];
        if (route->into == system) bound = larger(bound, evplan_step_bound(&bench.plan, system, route->into_kind, true));
    }
    return bound;
}

static void t_plan_need_equals_the_declared_kinds_and_instances(ctest_t *test) {
    evplan_counts counts = {0};
    club_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, CLUB_PLAN_KINDS);
    CHECK_EQ_U64(test, counts.instances, CLUB_PLAN_INSTANCES);
}

static void t_plan_has_references_left(ctest_t *test) {
    evplan_counts counts = {0};
    uint32_t left;
    club_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK(test, counts.refs <= CLUB_PLAN_REFS);
    left = CLUB_PLAN_REFS - counts.refs;
    (void)printf("club plan: %u of %d references used, %u left, %d must be left\n", counts.refs, CLUB_PLAN_REFS, left, CLUB_PLAN_REFS_LEAST_LEFT);
    CHECK_EQ_U64(test, left < CLUB_PLAN_REFS_LEAST_LEFT ? left : CLUB_PLAN_REFS_LEAST_LEFT, CLUB_PLAN_REFS_LEAST_LEFT);
}

static void t_plan_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, CLUB_PLAN_KINDS, 973);
    CHECK_EQ_U64(test, CLUB_ROUTES, 226);
    CHECK_EQ_U64(test, CLUB_BINDINGS, 113);
    CHECK_EQ_U64(test, CLUB_TABLES, 23);
}

static void t_the_systems_are_venue_money_outside_and_front(ctest_t *test) {
    CHECK_EQ_STR(test, club_application.name, "club");
    CHECK_EQ_U64(test, club_application.system_count, CLUB_SYSTEMS);
    CHECK(test, club_application.systems[CLUB_VENUE] == &venue_system);
    CHECK(test, club_application.systems[CLUB_MONEY] == &money_system);
    CHECK(test, club_application.systems[CLUB_OUTSIDE] == &outside_system);
    CHECK(test, club_application.systems[CLUB_FRONT] == &front_system);
    CHECK_EQ_U64(test, VENUE_SYSTEM_NUMBER, CLUB_VENUE + 1u);
    CHECK_EQ_U64(test, MONEY_SYSTEM_NUMBER, CLUB_MONEY + 1u);
    CHECK_EQ_U64(test, OUTSIDE_SYSTEM_NUMBER, CLUB_OUTSIDE + 1u);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, CLUB_FRONT + 1u);
    CHECK_EQ_U64(test, FRONT_SYSTEM_NUMBER, 4);
    CHECK(test, club_application.systems[CLUB_TRADE] == &trade_system);
    CHECK_EQ_U64(test, TRADE_SYSTEM_NUMBER, CLUB_TRADE + 1u);
    CHECK_EQ_U64(test, TRADE_SYSTEM_NUMBER, 5);
    CHECK(test, club_application.systems[CLUB_HOUSE] == &house_system);
    CHECK_EQ_U64(test, HOUSE_SYSTEM_NUMBER, CLUB_HOUSE + 1u);
    CHECK_EQ_U64(test, HOUSE_SYSTEM_NUMBER, 6);
    CHECK(test, club_application.systems[CLUB_POSTING] == &posting_system);
    CHECK_EQ_U64(test, POSTING_SYSTEM_NUMBER, CLUB_POSTING + 1u);
    CHECK_EQ_U64(test, POSTING_SYSTEM_NUMBER, 7);
    CHECK(test, club_application.systems[CLUB_INBOX] == &inbox_system);
    CHECK_EQ_U64(test, INBOX_SYSTEM_NUMBER, CLUB_INBOX + 1u);
    CHECK_EQ_U64(test, INBOX_SYSTEM_NUMBER, 8);
    CHECK(test, club_application.systems[CLUB_SCREENS] == &screens_system);
    CHECK_EQ_U64(test, SCREENS_SYSTEM_NUMBER, CLUB_SCREENS + 1u);
    CHECK_EQ_U64(test, SCREENS_SYSTEM_NUMBER, 9);
}

static void t_strict_wiring_check_finds_nothing(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
}

static void t_strict_plan_builds_in_both_modes(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    CHECK_EQ_U64(test, evplan_system_count(&bench.plan), CLUB_SYSTEMS);
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

static void t_without_the_envelope_route_the_check_fails(ctest_t *test) {
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_check(&bench, EVWIRE_STRICT, &report), EVWIRE_CROSS_WITHOUT_LINK);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), "cross-system-without-link");
    CHECK_EQ_U64(test, report.system, CLUB_VENUE);
    CHECK_EQ_U64(test, report.kind, VENUE_FOREIGN_CALL_REQUEST_1);
}

static void t_the_plan_without_the_envelope_route_is_refused_as_wiring(ctest_t *test) {
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_WIRING);
    CHECK(test, !bench.plan.built);
    club_bench_describe(&bench);
    club_bench_remove_route(&bench, 0);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_BENCH, &report), EVPLAN_OK);
}

static void t_no_placeholder_is_left(ctest_t *test) {
    CHECK_EQ_U64(test, money_system.subsystem_count, 5);
    CHECK_EQ_U64(test, outside_system.subsystem_count, 4);
    CHECK(test, money_system.foreign == &money_foreign);
    CHECK(test, outside_system.foreign == &outside_foreign);
    CHECK(test, venue_system.foreign == &venue_foreign);
    CHECK(test, front_system.foreign == &front_foreign);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        CHECK(test, club_application.systems[system]->step_bytes > 4096u);
        CHECK(test, club_application.systems[system]->input_count > 0u);
    }
}

static void t_each_system_declares_its_catalogs_and_front_runs_notify(ctest_t *test) {
    CHECK_EQ_STR(test, money_system.subsystems[0].catalog->name, "money.money");
    CHECK_EQ_STR(test, money_system.subsystems[4].catalog->name, "money.books");
    CHECK_EQ_STR(test, outside_system.subsystems[0].catalog->name, "outside.icash");
    CHECK_EQ_STR(test, outside_system.subsystems[3].catalog->name, "outside.sync");
    CHECK_EQ_STR(test, front_system.subsystems[1].catalog->name, "front.notify");
    CHECK_EQ_U64(test, front_system.subsystems[1].instance_count, FRONT_NOTIFY_INSTANCES);
    CHECK_EQ_U64(test, front_system.shared_count, FRONT_SHARED_INSTANCES);
}

static void t_the_step_bounds_stay_below_the_budgets_with_room(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        uint64_t budget = club_application.systems[system]->step_bytes;
        uint64_t needed = largest_bound(system) + EV_STEP_REFUSAL_BYTES;
        CHECK(test, needed <= budget);
        CHECK(test, needed <= budget - budget / 100u);
        CHECK(test, needed > budget / 2u);
    }
}

static void t_the_budgets_are_the_phase_4_ones(ctest_t *test) {
    CHECK_EQ_U64(test, venue_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, money_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, outside_system.step_bytes, 1048576);
    CHECK_EQ_U64(test, front_system.step_bytes, 4194304);
    CHECK_EQ_U64(test, trade_system.step_bytes, TRADE_STEP_BYTES);
    CHECK_EQ_U64(test, house_system.step_bytes, HOUSE_STEP_BYTES);
    CHECK_EQ_U64(test, posting_system.step_bytes, POSTING_STEP_BYTES);
    CHECK_EQ_U64(test, venue_system.inbox_inputs, 5);
    CHECK_EQ_U64(test, money_system.inbox_inputs, 5);
    CHECK_EQ_U64(test, outside_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, front_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, trade_system.inbox_inputs, 3);
    CHECK_EQ_U64(test, house_system.inbox_inputs, 4);
    CHECK_EQ_U64(test, posting_system.inbox_inputs, 8);
    CHECK_EQ_U64(test, inbox_system.inbox_inputs, 8);
    CHECK_EQ_U64(test, venue_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, money_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, outside_system.inbox_bytes, 196608);
    CHECK_EQ_U64(test, front_system.inbox_bytes, 131072);
    CHECK_EQ_U64(test, trade_system.inbox_bytes, 4096);
    CHECK_EQ_U64(test, house_system.inbox_bytes, 8192);
    CHECK_EQ_U64(test, posting_system.inbox_bytes, 65536);
    CHECK_EQ_U64(test, inbox_system.inbox_bytes, 196608);
    CHECK_EQ_U64(test, inbox_system.step_bytes, 4194304);
}

enum { CLUB_SERVED_SYSTEMS = 0x3fe };

static const evplan_instance *serve_instance(void) {
    for (uint16_t number = 0; number < CLUB_PLAN_INSTANCES; number++) {
        const evplan_instance *instance = evplan_instance_at(&bench.plan, CLUB_FRONT, number);
        if (instance == NULL) return NULL;
        if (instance->module == &mcpserve_module) return instance;
    }
    return NULL;
}

static void t_front_serves_the_tools_of_systems_1_to_9(ctest_t *test) {
    const evplan_instance *serve = NULL;
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    serve = serve_instance();
    CHECK(test, serve != NULL);
    if (serve == NULL) return;
    CHECK_EQ_U64(test, mcpserve_served_systems(&serve->view), CLUB_SERVED_SYSTEMS);
}


static bool club_wiring_catalog_has_header(const ev_catalog *catalog) {
    if (catalog == NULL || catalog->entries == NULL) return false;
    for (uint16_t index = 0u; index < catalog->entry_count; index++) {
        const ev_entry *entry = catalog->entries[index];
        if (entry == &outcall_request_headers_entry || entry == &outcall_answered_headers_entry) return true;
    }
    return false;
}

static bool club_wiring_system_has_header(const ev_system *system) {
    if (club_wiring_catalog_has_header(system->foreign)) return true;
    for (uint16_t part = 0u; part < system->subsystem_count; part++) {
        if (club_wiring_catalog_has_header(system->subsystems[part].catalog)) return true;
    }
    return false;
}

static void club_wiring_check_https_row(ctest_t *test, const https_kinds *row) {
    uint16_t headers = row->system == CLUB_POSTING ? 1u : 0u;
    uint16_t blobs = row->system == CLUB_INBOX ? 1u : 0u;
    CHECK_EQ_U64(test, row->blob_request_kind != 0 ? 1u : 0u, blobs);
    CHECK_EQ_U64(test, row->blob_answered_kind != 0 ? 1u : 0u, blobs);
    CHECK_EQ_U64(test, row->header_request_kind != 0 ? 1u : 0u, headers);
    CHECK_EQ_U64(test, row->header_answered_kind != 0 ? 1u : 0u, headers);
}

static void club_wiring_check_header_pair(ctest_t *test) {
    static root_wiring wiring;
    memset(&wiring, 0, sizeof wiring);
    for (uint16_t system = 0u; system < club_application.system_count; system++) {
        CHECK_EQ_U64(test, club_wiring_system_has_header(club_application.systems[system]),
                     system == CLUB_POSTING ? 1u : 0u);
    }
    for (uint16_t index = 0u; index < CLUB_BINDINGS; index++) {
        const root_binding *binding = &club_bindings[index];
        root_wish wish;
        if (binding->driver != ROOT_DRIVER_HTTPS) continue;
        wish = (root_wish){.system = binding->system, .kind = binding->kind, .reply = binding->reply,
                           .settle = binding->settle};
        CHECK(test, root_wire_call(&wiring, club_application.systems[binding->system], &wish));
    }
    CHECK_EQ_U64(test, wiring.call_count, 6);
    for (uint16_t row = 0u; row < wiring.call_count; row++) club_wiring_check_https_row(test, &wiring.calls[row]);
}

static void club_wiring_check_wallet_bytes(ctest_t *test) {
    static const char expected[] =
        "GET /api/wallets HTTP/1.1\r\nHost: www.vivapayments.com\r\n"
        "Authorization: Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ==\r\n"
        "Accept: application/json\r\nUser-Agent: simple-club/0.2\r\nConnection: close\r\n\r\n";
    static httpsx_request_t request;
    static httpsx_extra_t extra;
    static char storage[768];
    static core_buf_t out;
    memset(&request, 0, sizeof request);
    memset(&extra, 0, sizeof extra);
    request.method = core_str_from_cstr("GET");
    request.host = core_str_from_cstr("www.vivapayments.com");
    request.path = core_str_from_cstr("/api/wallets");
    request.authorization = core_str_from_cstr("Basic ZXhhbXBsZS1tZXJjaGFudDpleGFtcGxlLWtleQ==");
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    CHECK(test, httpsx_request_build(&out, &request, &extra, core_str_from_cstr("simple-club/0.2")));
    CHECK(test, core_str_eq(core_buf_str(&out), core_str_from_cstr(expected)));
}

static void t_wires_header_pair_only_for_posting_and_keeps_call_bytes(ctest_t *test) {
    club_wiring_check_header_pair(test);
    club_wiring_check_wallet_bytes(test);
}

CTEST_SUITE("club_wiring",
            {"wires_header_pair_only_for_posting_and_keeps_call_bytes",
             t_wires_header_pair_only_for_posting_and_keeps_call_bytes},
            {"plan_need_equals_the_declared_kinds_and_instances", t_plan_need_equals_the_declared_kinds_and_instances},
            {"plan_has_references_left", t_plan_has_references_left},
            {"plan_sizes_are_pinned", t_plan_sizes_are_pinned},
            {"front_serves_the_tools_of_systems_1_to_9", t_front_serves_the_tools_of_systems_1_to_9},
            {"the_systems_are_venue_money_outside_and_front", t_the_systems_are_venue_money_outside_and_front},
            {"strict_wiring_check_finds_nothing", t_strict_wiring_check_finds_nothing},
            {"strict_plan_builds_in_both_modes", t_strict_plan_builds_in_both_modes},
            {"without_the_envelope_route_the_check_fails", t_without_the_envelope_route_the_check_fails},
            {"the_plan_without_the_envelope_route_is_refused_as_wiring",
             t_the_plan_without_the_envelope_route_is_refused_as_wiring},
            {"no_placeholder_is_left", t_no_placeholder_is_left},
            {"each_system_declares_its_catalogs_and_front_runs_notify",
             t_each_system_declares_its_catalogs_and_front_runs_notify},
            {"the_step_bounds_stay_below_the_budgets_with_room", t_the_step_bounds_stay_below_the_budgets_with_room},
            {"the_budgets_are_the_phase_4_ones", t_the_budgets_are_the_phase_4_ones})
