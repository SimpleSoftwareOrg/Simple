#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/saved_kit.h"

enum {
    BORDERS = 16,
    RECORDS_CAP = 256,
    NEXT_CAP = 32,
    BODY_CAP = RAWFILE_MAX_BODY_BYTES,
    DROP_ROUTE = 2
};

static kit_host g_host;
static evlink g_folded;
static evlink g_loaded;
static evlink g_copy;
static unsigned char g_saved[EVLINK_SAVED_MOST];
static unsigned char g_other[EVLINK_SAVED_MOST];
static unsigned char g_body_one[BODY_CAP];
static unsigned char g_body_two[BODY_CAP];
static kit_record g_records[RECORDS_CAP];
static uint64_t g_borders[BORDERS];
static evlink_saved_next g_next_one[NEXT_CAP];
static evlink_saved_next g_next_two[NEXT_CAP];

static void build_quad_first(ctest_t *test, const evplan *first) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, first), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 4);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, DELTA, 1), RAWFILE_OK);
}

static void build_quad(ctest_t *test) {
    const evplan *first = kit_plan(0, &evlink_quad_first_application);
    const evplan *second = kit_plan(1, &evlink_quad_second_application);
    uint32_t count;
    uint32_t index;
    uint32_t found = 1;
    build_quad_first(test, first);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, second), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, DELTA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 4);
    CHECK_EQ_U64(test, kit_refuse(&g_host, ALPHA, GAMMA + 1u), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, second), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 2), RAWFILE_OK);
    count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK(test, count != UINT32_MAX);
    g_borders[0] = 64;
    for (index = 0; index < count && found < BORDERS - 1u; index++) {
        if (g_records[index].group > g_borders[found - 1u]) g_borders[found++] = g_records[index].group;
    }
    CHECK_EQ_U64(test, found, BORDERS - 1u);
    g_borders[BORDERS - 1u] = rawfile_synced_end(&g_host.file);
}

static void fill_loaded(ctest_t *test, const evplan *plan) {
    evlink_args args;
    CHECK(test, evlink_saved_fresh(&g_loaded, plan, &g_host.file));
    args = g_loaded.args;
    memset(&g_loaded, 0xA5, sizeof g_loaded);
    g_loaded.args = args;
}

static uint32_t fold_save_load(ctest_t *test, const evplan *plan, uint64_t until) {
    uint32_t size;
    CHECK(test, evlink_saved_fresh(&g_folded, plan, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_folded, 64, until));
    size = evlink_save(&g_folded, g_saved, sizeof g_saved);
    CHECK(test, size > 0);
    fill_loaded(test, plan);
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_saved, size), EVLINK_OK);
    return size;
}

static uint32_t expected_border_count(uint32_t border) {
    if (border == 0) return 4;
    if (border == 7 || border == 8) return 13;
    if (border <= 13) return 9;
    return border == 14 ? 8 : 6;
}

static void check_same_next(ctest_t *test, const evlink_saved_next *one, const evlink_saved_next *two, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) {
        CHECK_EQ_U64(test, one[index].target, two[index].target);
        CHECK_EQ_U64(test, one[index].kind, two[index].kind);
        CHECK_EQ_U64(test, one[index].offset, two[index].offset);
    }
}

static void check_dropped_pair(ctest_t *test, uint32_t border) {
    uint16_t route_one = 0;
    uint16_t route_two = 0;
    uint64_t off_one = 0;
    uint64_t off_two = 0;
    uint64_t want = g_host.events[border <= 3 ? 0 : 4].offset;
    CHECK(test, evlink_dropped_at(&g_copy, &route_one, &off_one));
    CHECK(test, evlink_dropped_at(&g_loaded, &route_two, &off_two));
    CHECK_EQ_U64(test, route_one, DROP_ROUTE);
    CHECK_EQ_U64(test, route_two, DROP_ROUTE);
    CHECK_EQ_U64(test, off_one, want);
    CHECK_EQ_U64(test, off_two, want);
}

static void check_ok_pair(ctest_t *test, uint32_t border) {
    uint32_t body_one = evlink_body(&g_copy, g_body_one, sizeof g_body_one);
    uint32_t body_two = evlink_body(&g_loaded, g_body_two, sizeof g_body_two);
    uint32_t count_one = evlink_saved_pending(&g_copy, g_next_one, NEXT_CAP);
    uint32_t count_two = evlink_saved_pending(&g_loaded, g_next_two, NEXT_CAP);
    CHECK(test, body_one > 0);
    CHECK_EQ_MEM(test, g_body_one, body_one, g_body_two, body_two);
    CHECK(test, count_one <= NEXT_CAP && count_two <= NEXT_CAP);
    CHECK_EQ_U64(test, count_one, expected_border_count(border));
    CHECK_EQ_U64(test, count_two, count_one);
    check_same_next(test, g_next_one, g_next_two, count_one);
}

static void check_rest(ctest_t *test, const evplan *plan, uint32_t border, uint32_t size) {
    evlink_saved_next want[6] = {
        {BETA, BETA_NOTE, g_host.events[7].offset},   {GAMMA, GAMMA_NOTE, g_host.events[6].offset},
        {GAMMA, GAMMA_NOTE, g_host.events[7].offset}, {DELTA, DELTA_NOTE, g_host.events[6].offset},
        {DELTA, DELTA_NOTE, g_host.events[7].offset}, {DELTA, DELTA_MARK, g_host.events[8].offset},
    };
    uint32_t count;
    fill_loaded(test, plan);
    CHECK_EQ_U64(test, evlink_load(&g_loaded, g_saved, size), EVLINK_OK);
    CHECK(test, evlink_saved_apply(&g_loaded, g_borders[border], UINT64_MAX));
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_OK);
    count = evlink_saved_pending(&g_loaded, g_next_two, NEXT_CAP);
    CHECK(test, count <= NEXT_CAP);
    CHECK_EQ_U64(test, count, 6);
    check_same_next(test, g_next_two, want, 6);
}

static void t_loaded_links_go_on_like_folded_ones(ctest_t *test) {
    const evplan *second = kit_plan(1, &evlink_quad_second_application);
    uint32_t border;
    build_quad(test);
    for (border = 0; border < BORDERS; border++) {
        uint32_t size = fold_save_load(test, second, g_borders[border]);
        evlink_rc want = border >= 1 && border <= 6 ? EVLINK_DROPPED : EVLINK_OK;
        g_copy = g_folded;
        CHECK_EQ_U64(test, evlink_begin(&g_copy), want);
        CHECK_EQ_U64(test, evlink_begin(&g_loaded), want);
        if (want == EVLINK_DROPPED) check_dropped_pair(test, border);
        else check_ok_pair(test, border);
        check_rest(test, second, border, size);
    }
}

static uint32_t expected_border_bytes(uint32_t border) {
    if (border == 0) return 864;
    return border <= 6 ? 992 : 1008;
}

static void t_a_loaded_value_has_every_field(ctest_t *test) {
    const evplan *second = kit_plan(1, &evlink_quad_second_application);
    uint32_t border;
    build_quad(test);
    for (border = 0; border < BORDERS; border++) {
        uint32_t size = fold_save_load(test, second, g_borders[border]);
        CHECK_EQ_U64(test, size, expected_border_bytes(border));
        CHECK(test, evlink_saved_same(&g_folded, &g_loaded));
        CHECK_EQ_U64(test, evlink_prior_outlet(&g_folded, ALPHA, ALPHA_NOTE),
                     evlink_prior_outlet(&g_loaded, ALPHA, ALPHA_NOTE));
        CHECK_EQ_U64(test, evlink_prior_outlet(&g_folded, ALPHA, ALPHA_MARK),
                     evlink_prior_outlet(&g_loaded, ALPHA, ALPHA_MARK));
    }
}

static void t_a_second_value_beside_a_running_host_is_a_fold(ctest_t *test) {
    const evplan *second = kit_plan(1, &evlink_quad_second_application);
    uint64_t old_end;
    uint32_t copied;
    uint32_t folded;
    build_quad(test);
    CHECK_EQ_U64(test, evlink_kit_walk(&g_host, second, false), EVLINK_OK);
    g_copy = g_host.links;
    old_end = rawfile_synced_end(&g_host.file);
    CHECK_EQ_U64(test, kit_write_open(&g_host), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, DELTA, 16), RAWFILE_OK);
    CHECK(test, evlink_saved_apply(&g_copy, old_end, rawfile_synced_end(&g_host.file)));
    CHECK(test, evlink_saved_fresh(&g_folded, second, &g_host.file));
    CHECK(test, evlink_saved_apply(&g_folded, 64, UINT64_MAX));
    copied = evlink_save(&g_copy, g_saved, sizeof g_saved);
    folded = evlink_save(&g_folded, g_other, sizeof g_other);
    CHECK_EQ_U64(test, copied, 1008);
    CHECK_EQ_MEM(test, g_saved, copied, g_other, folded);
    CHECK_EQ_U64(test, evlink_save(&g_host.links, g_saved, sizeof g_saved), 0);
}

static void t_what_a_newer_program_wrote_is_kept(ctest_t *test) {
    const evplan *pair = kit_plan(1, &evlink_pair_application);
    uint32_t size;
    uint32_t body_one;
    uint32_t body_two;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 8), RAWFILE_OK);
    size = fold_save_load(test, pair, UINT64_MAX);
    CHECK_EQ_U64(test, size, 840);
    CHECK_EQ_U64(test, evlink_future_systems(&g_loaded), 1);
    CHECK_EQ_U64(test, evlink_ahead_catalogs(&g_loaded), 2);
    CHECK_EQ_U64(test, g_loaded.route_count, 4);
    CHECK_EQ_U64(test, evlink_begin(&g_folded), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_OK);
    body_one = evlink_body(&g_folded, g_body_one, sizeof g_body_one);
    body_two = evlink_body(&g_loaded, g_body_two, sizeof g_body_two);
    CHECK_EQ_U64(test, body_one, 608);
    CHECK_EQ_MEM(test, g_body_one, body_one, g_body_two, body_two);
}

static void t_a_way_back_to_a_program_without_a_system_is_saved(ctest_t *test) {
    const evplan *pair = kit_plan(1, &evlink_pair_application);
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, pair), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_after_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    (void)fold_save_load(test, pair, UINT64_MAX);
    CHECK_EQ_U64(test, evlink_future_systems(&g_loaded), 1);
    CHECK(test, evlink_saved_same(&g_folded, &g_loaded));
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_loaded, BETA), 2);
}

static void t_an_unsafe_route_stays_unsafe(ctest_t *test) {
    const evplan *pair = kit_plan(1, &evlink_pair_application);
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_marked_application)), EVLINK_OK);
    (void)fold_save_load(test, pair, UINT64_MAX);
    CHECK_EQ_U64(test, g_loaded.unsafe, 1);
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_UNSAFE);
}

static void t_import_marks_are_kept(ctest_t *test) {
    const evplan *trio = kit_plan(0, &evlink_trio_backfill_application);
    uint64_t end;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    (void)fold_save_load(test, trio, UINT64_MAX);
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_IMPORT);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 2), RAWFILE_OK);
    end = rawfile_synced_end(&g_host.file);
    (void)fold_save_load(test, trio, UINT64_MAX);
    CHECK_EQ_U64(test, evlink_import_end(&g_loaded), end);
    CHECK_EQ_U64(test, evlink_begin(&g_loaded), EVLINK_OK);
}

CTEST_SUITE("evlink_saved",
            {"loaded_links_go_on_like_folded_ones", t_loaded_links_go_on_like_folded_ones},
            {"a_loaded_value_has_every_field", t_a_loaded_value_has_every_field},
            {"a_second_value_beside_a_running_host_is_a_fold", t_a_second_value_beside_a_running_host_is_a_fold},
            {"what_a_newer_program_wrote_is_kept", t_what_a_newer_program_wrote_is_kept},
            {"a_way_back_to_a_program_without_a_system_is_saved", t_a_way_back_to_a_program_without_a_system_is_saved},
            {"an_unsafe_route_stays_unsafe", t_an_unsafe_route_stays_unsafe},
            {"import_marks_are_kept", t_import_marks_are_kept})
