#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/saved_kit.h"

enum { SHORT = 5, LONG = 500, IN_ONE_GROUP = 50, TURNS_MOST = 4 * LONG, SAVED_CAP = EVLINK_SAVED_MOST, BODY_CAP = 8192 };

static kit_host g_host;
static evlink g_folded;
static evlink g_loaded;
static unsigned char g_saved[SAVED_CAP];
static _Alignas(8) unsigned char g_body[BODY_CAP];

static bool quiet_for(uint32_t count) {
    for (uint32_t left = count; left > 0;) {
        uint32_t part = left < IN_ONE_GROUP ? left : IN_ONE_GROUP;
        if (kit_emit(&g_host, ALPHA, ALPHA_MARK, part) != RAWFILE_OK) return false;
        left -= part;
    }
    return true;
}

static evlink_rc read_for(evlink *links, uint16_t target, uint32_t *records, evlink_delivery *delivery) {
    evlink_rc result = EVLINK_LATER;
    *records = 0;
    while (result == EVLINK_LATER && *records < TURNS_MOST) {
        evlink_allowance allowance = {.left = 1, .record_cost = 1, .byte_cost = 0};
        result = evlink_peek_within(links, target, &allowance, delivery);
        if (result == EVLINK_LATER) *records += 1u;
    }
    return result;
}

static bool reads_only_the_open(evlink *links, uint16_t target) {
    evlink_delivery delivery;
    uint32_t records;
    return read_for(links, target, &records, &delivery) == EVLINK_END && records == 1;
}

static bool finds_at_once(uint16_t target, uint64_t offset) {
    evlink_delivery delivery;
    uint32_t records;
    if (read_for(&g_host.links, target, &records, &delivery) != EVLINK_OK) return false;
    return records == 0 && delivery.record.offset == offset;
}

static void t_a_start_reads_no_more_of_a_long_file(ctest_t *test) {
    static const uint32_t lengths[] = {0, SHORT, LONG};
    const evplan *plan = kit_plan(0, &trio_application);
    for (uint32_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        CHECK(test, link_kit_start());
        CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
        CHECK(test, quiet_for(lengths[index]));
        CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
        for (uint16_t target = ALPHA; target <= GAMMA; target++) CHECK(test, reads_only_the_open(&g_host.links, target));
    }
}

static void t_what_waits_far_behind_is_found_at_once(ctest_t *test) {
    const evplan *plan = kit_plan(0, &trio_application);
    uint64_t note;
    uint64_t refusal;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, quiet_for(SHORT));
    note = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK(test, quiet_for(LONG));
    refusal = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_refuse(&g_host, BETA, ALPHA + 1u), RAWFILE_OK);
    CHECK(test, quiet_for(SHORT));
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, finds_at_once(GAMMA, note) && finds_at_once(BETA, note));
    CHECK(test, finds_at_once(ALPHA, refusal));
    evlink_take(&g_host.links, GAMMA);
    evlink_take(&g_host.links, BETA);
    CHECK(test, reads_only_the_open(&g_host.links, GAMMA) && reads_only_the_open(&g_host.links, BETA));
}

static void t_what_was_taken_is_not_looked_for_again(ctest_t *test) {
    const evplan *plan = kit_plan(0, &trio_application);
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, SHORT), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK(test, quiet_for(LONG));
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, reads_only_the_open(&g_host.links, GAMMA) && reads_only_the_open(&g_host.links, BETA));
}

static void t_a_route_added_late_does_not_look_before_itself(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK(test, quiet_for(LONG));
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK(test, reads_only_the_open(&g_host.links, BETA));
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    CHECK(test, reads_only_the_open(&g_host.links, BETA));
}

static bool write_open_with_position(uint16_t target, uint64_t position) {
    uint32_t bytes;
    g_host.links.starts++;
    g_host.links.targets[target].next = position;
    g_host.links.targets[target].ready = false;
    bytes = evlink_body(&g_host.links, g_body, sizeof g_body);
    kit_group_begin(&g_host);
    return bytes != 0 && kit_group_body(&g_host, RAWFILE_OPEN, g_body, bytes) && kit_group_commit(&g_host) == RAWFILE_OK;
}

static void t_a_position_moved_back_is_searched_from_there(ctest_t *test) {
    const evplan *plan = kit_plan(0, &trio_application);
    uint64_t first;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    first = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_drain(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK(test, write_open_with_position(GAMMA, first));
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, GAMMA), 2);
}

static void t_a_saved_state_keeps_the_note(ctest_t *test) {
    const evplan *plan = kit_plan(0, &trio_application);
    evlink_delivery delivery;
    uint32_t records = 0;
    uint32_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, quiet_for(LONG));
    CHECK(test, evlink_saved_fresh(&g_folded, plan, &g_host.file) && evlink_saved_apply(&g_folded, 64, UINT64_MAX));
    size = evlink_save(&g_folded, g_saved, sizeof g_saved);
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_saved, size), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_OK);
    CHECK_EQ_U64(test, read_for(&g_loaded, GAMMA, &records, &delivery), EVLINK_END);
    CHECK_EQ_U64(test, records, 0);
}

static void t_a_search_goes_on_where_it_stopped(ctest_t *test) {
    const evplan *plan = kit_plan(0, &trio_application);
    evlink_delivery delivery;
    uint32_t records = 0;
    uint64_t note;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK(test, quiet_for(LONG));
    note = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, read_for(&g_host.links, GAMMA, &records, &delivery), EVLINK_OK);
    CHECK_EQ_U64(test, records, LONG + 1u);
    CHECK_EQ_U64(test, delivery.record.offset, note);
}

CTEST_SUITE("evlink_note", {"a_start_reads_no_more_of_a_long_file", t_a_start_reads_no_more_of_a_long_file},
            {"what_waits_far_behind_is_found_at_once", t_what_waits_far_behind_is_found_at_once},
            {"what_was_taken_is_not_looked_for_again", t_what_was_taken_is_not_looked_for_again},
            {"a_route_added_late_does_not_look_before_itself", t_a_route_added_late_does_not_look_before_itself},
            {"a_position_moved_back_is_searched_from_there", t_a_position_moved_back_is_searched_from_there},
            {"a_saved_state_keeps_the_note", t_a_saved_state_keeps_the_note},
            {"a_search_goes_on_where_it_stopped", t_a_search_goes_on_where_it_stopped})
