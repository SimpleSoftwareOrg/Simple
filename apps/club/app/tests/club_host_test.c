#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/club_house.h"
#include "apps/club/app/club_inbox.h"
#include "apps/club/app/club_posting.h"
#include "apps/club/app/club_screens.h"
#include "apps/club/app/club_trade.h"
#include "apps/club/app/tests/club_kit.h"
#include "apps/demo/app/demo_app.h"
#include "ctest/ctest.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/system/money_system.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/system/outside_system.h"
#include "systems/venue/system/venue_system.h"

enum { MEDIA_PLACES = 2 };
enum { MARK_F = 28729848, MARK_S = 32932384, MARK_D = 142966784, MARK_P = 175899168 };

static uint64_t slack(void) {
    return 2u * (uint64_t)club_host.block_bytes;
}

static uint64_t group_with_commit(void) {
    return (uint64_t)club_host.group_bytes + RAWFILE_COMMIT_BYTES + slack();
}

static uint64_t mark_f(void) {
    uint64_t floor = RAWFILE_CUT_HEAD_BYTES + group_with_commit() + RAWFILE_FIRST_GROUP_MAX + slack();
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        floor += (uint64_t)club_application.systems[system]->step_bytes + RAWFILE_COMMIT_BYTES + slack();
    }
    return floor;
}

static uint64_t mark_d(void) {
    uint64_t drain = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        uint64_t inputs = (uint64_t)declared->inbox_inputs + (system == CLUB_FRONT ? 1u : 0u);
        drain += inputs * declared->step_bytes;
    }
    return drain;
}

static void t_every_outlet_has_a_binding(ctest_t *test) {
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        for (uint16_t outlet = 0; outlet < declared->outlet_count; outlet++) {
            CHECK(test, club_bound(system, declared->outlets[outlet].kind));
        }
    }
}

static void t_every_binding_fits_the_root(ctest_t *test) {
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        CHECK(test, club_binding_fits(&club_bindings[index]));
    }
}

static void t_a_binding_to_the_wrong_driver_does_not_fit(ctest_t *test) {
    root_binding binding = club_bindings[4];
    binding.driver = ROOT_DRIVER_SOCKET;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[0];
    binding.driver = ROOT_DRIVER_CONSOLE;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[7];
    binding.system = CLUB_MONEY;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[21];
    binding.reply = D1_OUTCALL_ANSWERED;
    CHECK(test, !club_binding_fits(&binding));
    binding = club_bindings[21];
    binding.system = CLUB_MONEY;
    CHECK(test, !club_binding_fits(&binding));
}

static void t_only_the_icash_and_d1_answers_are_settled(ctest_t *test) {
    uint32_t settled = 0;
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        const root_binding *binding = &club_bindings[index];
        if (binding->settle == NULL) continue;
        settled++;
        CHECK_EQ_U64(test, binding->driver, ROOT_DRIVER_HTTPS);
        if (binding->reply == ICASH_OUTCALL_ANSWERED) CHECK(test, binding->settle == outside_settle_icash);
        else CHECK(test, binding->reply == D1_OUTCALL_ANSWERED && binding->settle == outside_settle_d1);
    }
    CHECK_EQ_U64(test, settled, 2);
}

static void t_fronts_refusal_outlet_is_bound_to_the_socket(ctest_t *test) {
    CHECK(test, club_outlet_of(club_application.systems[CLUB_FRONT], MCP_HTTP_REFUSED));
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].kind != MCP_HTTP_REFUSED) continue;
        CHECK_EQ_U64(test, club_bindings[index].system, CLUB_FRONT);
        CHECK_EQ_U64(test, club_bindings[index].driver, ROOT_DRIVER_SOCKET);
    }
    CHECK(test, club_bound(CLUB_FRONT, MCP_HTTP_REFUSED));
}

static void t_fronts_blob_notice_is_an_input_and_needs_no_binding(ctest_t *test) {
    CHECK(test, club_input_of(club_application.systems[CLUB_FRONT], MCP_IO_BLOB_STORED));
    CHECK(test, !club_bound(CLUB_FRONT, MCP_IO_BLOB_STORED));
    CHECK(test, !club_outlet_of(club_application.systems[CLUB_FRONT], MCP_IO_BLOB_STORED));
}

static uint16_t inputs_of(uint16_t system, const ev_entry *entry, bool bound) {
    const ev_system *declared = club_application.systems[system];
    uint16_t found = 0;
    for (uint16_t index = 0; index < declared->input_count; index++) {
        if (declared->inputs[index].entry == entry && club_bound(system, declared->inputs[index].kind) == bound) found++;
    }
    return found;
}

static void t_no_blob_notice_of_any_system_is_bound(ctest_t *test) {
    uint16_t notices = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        CHECK_EQ_U64(test, inputs_of(system, &io_blob_stored_entry, true), 0);
        notices = (uint16_t)(notices + inputs_of(system, &io_blob_stored_entry, false));
    }
    CHECK_EQ_U64(test, notices, 10);
    CHECK_EQ_U64(test, inputs_of(CLUB_OUTSIDE, &io_blob_stored_entry, false), 3);
    CHECK_EQ_U64(test, inputs_of(CLUB_HOUSE, &io_blob_stored_entry, false), 1);
    CHECK_EQ_U64(test, inputs_of(CLUB_POSTING, &io_blob_stored_entry, false), 3);
    CHECK_EQ_U64(test, inputs_of(CLUB_INBOX, &io_blob_stored_entry, false), 2);
}

static bool answered_through_https(uint16_t system, uint16_t reply) {
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        const root_binding *binding = &club_bindings[index];
        if (binding->system == system && binding->reply == reply && binding->driver == ROOT_DRIVER_HTTPS) return true;
    }
    return false;
}

static uint16_t store_bindings_of(uint16_t system) {
    uint16_t found = 0;
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].system != system || club_bindings[index].driver != ROOT_DRIVER_BLOBS) continue;
        if (club_bindings[index].reply == KNOWHOW_IO_BLOB_STORED) found++;
    }
    return found;
}

static void t_houses_blob_writes_are_bound_to_the_store(ctest_t *test) {
    root_binding binding = {.system = CLUB_HOUSE, .kind = KNOWHOW_IO_BLOB_PART, .reply = KNOWHOW_IO_BLOB_STORED,
                            .driver = ROOT_DRIVER_BLOBS};
    CHECK_EQ_U64(test, store_bindings_of(CLUB_HOUSE), 2);
    CHECK(test, club_bound(CLUB_HOUSE, KNOWHOW_IO_BLOB_PART));
    CHECK(test, club_bound(CLUB_HOUSE, KNOWHOW_IO_BLOB_CLOSE));
    CHECK(test, club_binding_fits(&binding));
    binding.reply = KNOWHOW_CLOCK_WAKE;
    CHECK(test, !club_binding_fits(&binding));
    binding.reply = KNOWHOW_IO_BLOB_STORED;
    binding.kind = KNOWHOW_CLOCK_WAKE;
    CHECK(test, !club_binding_fits(&binding));
    binding.kind = KNOWHOW_IO_BLOB_CLOSE;
    binding.system = CLUB_TRADE;
    CHECK(test, !club_binding_fits(&binding));
}

static void t_every_outcall_answer_comes_from_an_https_binding(ctest_t *test) {
    uint16_t answers = 0;
    uint16_t header_answers = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        for (uint16_t index = 0; index < declared->input_count; index++) {
            const ev_entry *entry = declared->inputs[index].entry;
            if (entry == &outcall_answered_headers_entry) header_answers++;
            if (entry != &outcall_answered_entry && entry != &outcall_answered_headers_entry) continue;
            CHECK(test, answered_through_https(system, declared->inputs[index].kind));
            if (entry == &outcall_answered_entry) answers++;
        }
    }
    CHECK_EQ_U64(test, answers, 6);
    CHECK_EQ_U64(test, header_answers, 1);
    CHECK(test, answered_through_https(CLUB_OUTSIDE, ICASH_OUTCALL_ANSWERED));
}

static void t_the_https_binding_names_fronts_answer(ctest_t *test) {
    const root_binding *binding = &club_bindings[5];
    CHECK_EQ_U64(test, binding->driver, ROOT_DRIVER_HTTPS);
    CHECK_EQ_U64(test, binding->kind, MCP_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, binding->reply, MCP_OUTCALL_ANSWERED);
}

static bool ticks(const ev_application *application, const root_binding *binding) {
    const ev_system *system = application->systems[binding->system];
    if (binding->driver != ROOT_DRIVER_CLOCK) return false;
    for (uint16_t index = 0; index < system->input_count; index++) {
        if (system->inputs[index].kind == binding->kind) return system->inputs[index].entry == &clock_tick_entry;
    }
    return false;
}

static void t_every_tick_input_has_a_clock_binding(ctest_t *test) {
    uint16_t clocks = 0;
    CHECK(test, club_bound(CLUB_FRONT, MCP_CLOCK_TICK));
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (ticks(&club_application, &club_bindings[index])) clocks++;
    }
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        CHECK_EQ_U64(test, inputs_of(system, &clock_tick_entry, false), 0);
    }
    CHECK_EQ_U64(test, clocks, 26);
    CHECK_EQ_U64(test, inputs_of(CLUB_VENUE, &clock_tick_entry, true), 5);
    CHECK_EQ_U64(test, inputs_of(CLUB_MONEY, &clock_tick_entry, true), 5);
    CHECK_EQ_U64(test, inputs_of(CLUB_OUTSIDE, &clock_tick_entry, true), 4);
    CHECK_EQ_U64(test, inputs_of(CLUB_FRONT, &clock_tick_entry, true), 1);
    CHECK_EQ_U64(test, inputs_of(CLUB_TRADE, &clock_tick_entry, true), 3);
    CHECK_EQ_U64(test, inputs_of(CLUB_HOUSE, &clock_tick_entry, true), 2);
    CHECK_EQ_U64(test, inputs_of(CLUB_POSTING, &clock_tick_entry, true), 3);
    CHECK_EQ_U64(test, inputs_of(CLUB_INBOX, &clock_tick_entry, true), 2);
    CHECK_EQ_U64(test, inputs_of(CLUB_SCREENS, &clock_tick_entry, true), 1);
}

static uint16_t clock_bindings_of(const ev_application *application, const root_binding *bindings, uint16_t count,
                                  uint16_t system) {
    uint16_t clocks = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (ticks(application, &bindings[index]) && bindings[index].system == system) clocks++;
    }
    return clocks;
}

static uint16_t clock_bindings_in(const ev_application *application, const root_binding *bindings, uint16_t count) {
    uint16_t clocks = 0;
    for (uint16_t index = 0; index < count; index++) {
        if (ticks(application, &bindings[index])) clocks++;
    }
    return clocks;
}

static void check_inboxes(ctest_t *test, const ev_application *application, const root_binding *bindings, uint16_t count) {
    uint16_t counted = 0;
    for (uint16_t system = 0; system < application->system_count; system++) {
        uint16_t clocks = clock_bindings_of(application, bindings, count, system);
        CHECK(test, application->systems[system]->inbox_inputs >= clocks);
        counted += clocks;
    }
    CHECK(test, counted > 0);
    CHECK_EQ_U64(test, counted, clock_bindings_in(application, bindings, count));
}

static void t_every_system_inbox_holds_its_clock_ticks(ctest_t *test) {
    check_inboxes(test, &club_application, club_bindings, CLUB_BINDINGS);
    check_inboxes(test, &demo_served_application, demo_served_bindings, DEMO_SERVED_BINDINGS);
}

static void t_the_media_rows_are_houses_and_fit_its_inbox(ctest_t *test) {
    uint16_t rows = 0;
    uint16_t ticking = clock_bindings_of(&club_application, club_bindings, CLUB_BINDINGS, CLUB_HOUSE);
    root_binding binding = {.system = CLUB_HOUSE, .kind = CASES_UPLOAD_ASKED, .driver = ROOT_DRIVER_MEDIA};
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        if (club_bindings[index].driver != ROOT_DRIVER_MEDIA) continue;
        CHECK_EQ_U64(test, club_bindings[index].system, CLUB_HOUSE);
        rows++;
    }
    CHECK_EQ_U64(test, rows, 8);
    CHECK_EQ_U64(test, club_application.systems[CLUB_HOUSE]->inbox_inputs, ticking + MEDIA_PLACES);
    CHECK(test, club_binding_fits(&binding));
    binding.kind = KNOWHOW_CLOCK_WAKE;
    CHECK(test, !club_binding_fits(&binding));
    binding.kind = CASES_UPLOAD_ASKED;
    binding.system = CLUB_TRADE;
    CHECK(test, !club_binding_fits(&binding));
}

static void t_the_marks_are_computed_from_the_declared_budgets(ctest_t *test) {
    uint64_t group = group_with_commit();
    CHECK_EQ_U64(test, mark_f(), MARK_F);
    CHECK_EQ_U64(test, mark_f() + group, MARK_S);
    CHECK_EQ_U64(test, mark_d(), MARK_D);
    CHECK_EQ_U64(test, evhost_drain_bytes(&club_host), MARK_D);
    CHECK_EQ_U64(test, mark_f() + group + mark_d(), MARK_P);
}

static void t_the_marks_differ_from_the_predictions_as_the_readme_lists(ctest_t *test) {
    CHECK_EQ_I64(test, (int64_t)24199472 - (int64_t)MARK_F, -4530376);
    CHECK_EQ_I64(test, (int64_t)32596312 - (int64_t)MARK_S, -336072);
    CHECK_EQ_I64(test, (int64_t)MARK_D - (int64_t)62914560, 80052224);
    CHECK_EQ_I64(test, (int64_t)MARK_P - (int64_t)95510872, 80388296);
}

static void t_the_group_is_the_largest_step_budget(ctest_t *test) {
    uint32_t largest = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        if (club_application.systems[system]->step_bytes > largest) largest = club_application.systems[system]->step_bytes;
    }
    CHECK_EQ_U64(test, club_host.group_bytes, largest);
    CHECK_EQ_U64(test, club_host.group_bytes, 4194304);
}

static void t_the_template_host_holds_the_application(ctest_t *test) {
    evhost_config config = club_host;
    CHECK(test, config.application == &club_application);
    CHECK_EQ_U64(test, evhost_memory_bytes(&config), 0);
    config.reserve_bytes = mark_d();
    config.refusal_limit = 8;
    CHECK(test, evhost_memory_bytes(&config) > 0);
    CHECK(test, evhost_memory_bytes(&config) <= config.memory.size);
    config.reserve_bytes = mark_d() - 1u;
    CHECK_EQ_U64(test, evhost_memory_bytes(&config), 0);
}

static void t_the_template_tables_and_scratch_hold_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, club_host.tables.kind_cap, CLUB_PLAN_KINDS);
    CHECK_EQ_U64(test, club_host.tables.ref_cap, CLUB_PLAN_REFS);
    CHECK_EQ_U64(test, club_host.tables.instance_cap, CLUB_PLAN_INSTANCES);
    CHECK(test, club_host.scratch_bytes >= sizeof(mcpserve_scratch));
    CHECK(test, club_host.scratch_bytes >= sizeof(reply_scratch));
    CHECK(test, club_host.scratch_bytes >= VENUE_SCRATCH_BYTES);
    CHECK(test, club_host.scratch_bytes >= MONEY_SCRATCH_BYTES);
    CHECK(test, club_host.scratch_bytes >= OUTSIDE_SCRATCH_BYTES);
    CHECK(test, club_host.scratch_bytes >= INBOX_SCRATCH_BYTES);
}

static uint32_t catalogs_of(const ev_system *system) {
    return 1u + (system->foreign != NULL ? 1u : 0u) + system->subsystem_count;
}

static void t_the_template_keeps_two_head_rows_for_every_catalog(ctest_t *test) {
    uint32_t catalogs = 0;
    for (uint16_t index = 0; index < club_application.system_count; index++) {
        catalogs += catalogs_of(club_application.systems[index]);
    }
    CHECK(test, club_host.head_rows != NULL);
    CHECK(test, club_host.head_cap >= 2u * catalogs);
    CHECK(test, club_host.head_rows[0].catalog == NULL);
}

static void t_the_template_memory_fits_a_replay(ctest_t *test) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.tables = club_host.tables;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    CHECK(test, evreplay_memory_bytes(&config) > 0);
    CHECK(test, evreplay_memory_bytes(&config) <= club_host.memory.size);
    CHECK_EQ_U64(test, club_host.memory.size, 9125968);
}

static void t_only_fronts_close_may_wait(ctest_t *test) {
    CHECK_EQ_U64(test, club_host.wait_kind_count, 1);
    CHECK_EQ_U64(test, club_host.wait_kinds[0].system, CLUB_FRONT);
    CHECK_EQ_U64(test, club_host.wait_kinds[0].kind, MCP_HTTP_CLOSED);
    CHECK(test, club_input_of(club_application.systems[CLUB_FRONT], MCP_HTTP_CLOSED));
}

CTEST_SUITE("club_host",
            {"every_outlet_has_a_binding", t_every_outlet_has_a_binding},
            {"every_binding_fits_the_root", t_every_binding_fits_the_root},
            {"a_binding_to_the_wrong_driver_does_not_fit", t_a_binding_to_the_wrong_driver_does_not_fit},
            {"only_the_icash_and_d1_answers_are_settled", t_only_the_icash_and_d1_answers_are_settled},
            {"fronts_refusal_outlet_is_bound_to_the_socket", t_fronts_refusal_outlet_is_bound_to_the_socket},
            {"fronts_blob_notice_is_an_input_and_needs_no_binding",
             t_fronts_blob_notice_is_an_input_and_needs_no_binding},
            {"the_https_binding_names_fronts_answer", t_the_https_binding_names_fronts_answer},
            {"no_blob_notice_of_any_system_is_bound", t_no_blob_notice_of_any_system_is_bound},
            {"houses_blob_writes_are_bound_to_the_store", t_houses_blob_writes_are_bound_to_the_store},
            {"every_outcall_answer_comes_from_an_https_binding", t_every_outcall_answer_comes_from_an_https_binding},
            {"every_tick_input_has_a_clock_binding", t_every_tick_input_has_a_clock_binding},
            {"every_system_inbox_holds_its_clock_ticks", t_every_system_inbox_holds_its_clock_ticks},
            {"the_media_rows_are_houses_and_fit_its_inbox", t_the_media_rows_are_houses_and_fit_its_inbox},
            {"the_marks_are_computed_from_the_declared_budgets", t_the_marks_are_computed_from_the_declared_budgets},
            {"the_marks_differ_from_the_predictions_as_the_readme_lists",
             t_the_marks_differ_from_the_predictions_as_the_readme_lists},
            {"the_group_is_the_largest_step_budget", t_the_group_is_the_largest_step_budget},
            {"the_template_host_holds_the_application", t_the_template_host_holds_the_application},
            {"the_template_tables_and_scratch_hold_the_plan", t_the_template_tables_and_scratch_hold_the_plan},
            {"the_template_keeps_two_head_rows_for_every_catalog", t_the_template_keeps_two_head_rows_for_every_catalog},
            {"the_template_memory_fits_a_replay", t_the_template_memory_fits_a_replay},
            {"only_fronts_close_may_wait", t_only_fronts_close_may_wait})
