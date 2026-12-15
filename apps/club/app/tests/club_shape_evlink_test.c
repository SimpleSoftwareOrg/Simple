#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/club_shape.h"
#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

typedef struct gate_answer {
    bool started;
    bool older;
    bool opens;
    bool returns;
} gate_answer;

static const ev_route g_both_routes[] = {
    {ALPHA, ALPHA_NOTE, BETA, BETA_NOTE, &src_note_entry, false},
    {ALPHA, ALPHA_MARK, BETA, BETA_MARK, &src_mark_entry, false},
};
static ev_application g_relisted;

static const ev_application *const g_shapes[] = {
    &evlink_pair_application, &pair_retiring_application, &pair_marked_application, &pair_mark_backfill_application,
    &pair_both_backfill_application, &pair_note_retired_application, &pair_routeless_application, &pair_noted_application,
    &pair_grown_application, &evlink_pair_renamed_application, &pair_bare_application, &solo_application, &trio_application,
    &trio_less_application, &evlink_trio_backfill_application, &trio_alone_application, &trio_moved_application,
    &evlink_after_application, &after_unsafe_application, &g_relisted,
};

enum { SHAPES = sizeof g_shapes / sizeof g_shapes[0] };

static kit_host g_host;
static char g_before[CLUB_SHAPE_BYTES];
static club_shape_report g_report;

static void relist_the_retired_route(void) {
    g_relisted = pair_retiring_application;
    g_relisted.routes = g_both_routes;
    g_relisted.route_count = sizeof g_both_routes / sizeof g_both_routes[0];
}

static gate_answer deploy_and_roll_back(const ev_application *live, const ev_application *next) {
    gate_answer answer = {false, false, false, false};
    if (!link_kit_start()) return answer;
    answer.started = evlink_kit_open(&g_host, kit_plan(0, live)) == EVLINK_OK;
    answer.opens = evlink_kit_open(&g_host, kit_plan(1, next)) == EVLINK_OK;
    if (!answer.opens) return answer;
    answer.older = evlink_future_systems(&g_host.links) > 0 || evlink_ahead_catalogs(&g_host.links) > 0;
    answer.returns = evlink_kit_open(&g_host, kit_plan(0, live)) == EVLINK_OK;
    return answer;
}

static bool passes(const ev_application *live, const ev_application *next) {
    size_t bytes = club_shape_write(live, g_before, sizeof g_before);
    club_shape_finding finding = club_shape_judge(next, g_before, bytes, &g_report);
    return finding == CLUB_SHAPE_SAME || finding == CLUB_SHAPE_STALE;
}

static bool same_route(const ev_route *one, const ev_route *other) {
    return one->from == other->from && one->from_kind == other->from_kind && one->into == other->into &&
           one->into_kind == other->into_kind;
}

static bool retires(const ev_application *application, const ev_route *route) {
    for (uint16_t index = 0; index < application->retired_count; index++) {
        if (same_route(&application->retired[index], route)) return true;
    }
    return false;
}

static bool forgets_a_retired_route(const ev_application *live, const ev_application *next) {
    for (uint16_t index = 0; index < live->retired_count; index++) {
        if (!retires(next, &live->retired[index])) return true;
    }
    return false;
}

static bool agree(ctest_t *test, uint32_t live, uint32_t next) {
    gate_answer gate = deploy_and_roll_back(g_shapes[live], g_shapes[next]);
    bool safe = gate.opens && gate.returns && !gate.older && !forgets_a_retired_route(g_shapes[live], g_shapes[next]);
    bool passed = passes(g_shapes[live], g_shapes[next]);
    CHECK(test, gate.started);
    if (safe != passed) {
        fprintf(stderr, "%u -> %u: opens %d, returns %d, older %d, judge %d\n", (unsigned)live, (unsigned)next, gate.opens,
                gate.returns, gate.older, (int)g_report.finding);
    }
    return safe == passed;
}

static void t_the_judge_passes_exactly_what_evlink_can_roll_back(ctest_t *test) {
    uint32_t passed = 0;
    relist_the_retired_route();
    for (uint32_t live = 0; live < SHAPES; live++) {
        for (uint32_t next = 0; next < SHAPES; next++) {
            CHECK(test, agree(test, live, next));
            if (passes(g_shapes[live], g_shapes[next])) passed++;
        }
    }
    CHECK(test, passed > SHAPES);
    CHECK(test, passed < (uint32_t)SHAPES * SHAPES);
}

static void t_a_route_retired_before_may_be_listed_again(ctest_t *test) {
    gate_answer gate;
    relist_the_retired_route();
    gate = deploy_and_roll_back(&pair_retiring_application, &g_relisted);
    CHECK(test, gate.opens && gate.returns);
    CHECK(test, passes(&pair_retiring_application, &g_relisted));
    CHECK(test, !passes(&evlink_pair_application, &g_relisted));
    CHECK_EQ_U64(test, g_report.finding, CLUB_SHAPE_UNSAFE);
}

static void t_evlink_cannot_tell_a_shrunk_shape_from_a_newer_file(ctest_t *test) {
    gate_answer gate = deploy_and_roll_back(&pair_grown_application, &evlink_pair_application);
    CHECK(test, gate.opens && gate.returns && gate.older);
    CHECK(test, !passes(&pair_grown_application, &evlink_pair_application));
    CHECK_EQ_U64(test, g_report.finding, CLUB_SHAPE_CATALOG);
}

static void t_a_changed_layout_is_not_in_the_lock(ctest_t *test) {
    CHECK(test, !deploy_and_roll_back(&pair_routeless_application, &evlink_pair_forked_application).opens);
    CHECK(test, passes(&pair_routeless_application, &evlink_pair_forked_application));
}

CTEST_SUITE("club_shape_evlink",
            {"the_judge_passes_exactly_what_evlink_can_roll_back", t_the_judge_passes_exactly_what_evlink_can_roll_back},
            {"a_route_retired_before_may_be_listed_again", t_a_route_retired_before_may_be_listed_again},
            {"evlink_cannot_tell_a_shrunk_shape_from_a_newer_file", t_evlink_cannot_tell_a_shrunk_shape_from_a_newer_file},
            {"a_changed_layout_is_not_in_the_lock", t_a_changed_layout_is_not_in_the_lock})
