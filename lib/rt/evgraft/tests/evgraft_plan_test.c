#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"
#include "lib/rt/evplan/evplan.h"

static evgraft_kit_buf graft_buf;
static evgraft_kit_plan orig_plan_box;
static evgraft_kit_plan graft_plan_box;
static evgraft_twin_grown grown;

typedef struct rec_out {
    ev_out base;
    unsigned char buf[128];
    uint32_t used;
    uint16_t kinds[4];
    uint32_t lens[4];
    uint32_t count;
} rec_out;

static unsigned char *rec_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    rec_out *rec = out->host;
    if (rec->count >= 4 || len > sizeof rec->buf - rec->used) return NULL;
    rec->kinds[rec->count] = kind;
    rec->lens[rec->count] = len;
    return rec->buf + rec->used;
}

static void rec_commit(ev_out *out) {
    rec_out *rec = out->host;
    rec->used += rec->lens[rec->count];
    rec->count++;
}

static const ev_out_ops rec_out_ops = {.reserve = rec_reserve, .commit = rec_commit};

static void run_demo_events(const evplan *plan, rec_out *rec, unsigned char fold_state[GRAFT_DESK_STATE_BYTES]) {
    const evplan_instance *desk = evplan_instance_at(plan, GRAFT_KIOSK_INDEX, 0);
    graft_ask_ev ask = {.request = 7, .amount = 42};
    graft_added_ev added = {.request = 7, .total = 52};
    ev_head head = {.len = sizeof ask, .kind = GRAFT_DESK_ASK, .seq = 1, .time_us = 100};
    memset(rec, 0, sizeof *rec);
    rec->base = (ev_out){.ops = &rec_out_ops, .host = rec};
    desk->module->handlers[0].handle(&desk->view, &head, (const unsigned char *)&ask, &rec->base);
    desk->module->handlers[1].handle(&desk->view, &head, (const unsigned char *)&added, &rec->base);
    memset(fold_state, 0, GRAFT_DESK_STATE_BYTES);
    desk->module->selectors[0].folds[0].fold(fold_state, &head, (const unsigned char *)&ask);
    desk->module->selectors[0].folds[2].fold(fold_state, &head, (const unsigned char *)&added);
}

static void check_plans_equal(ctest_t *test, const evplan *left, const evplan *right) {
    uint16_t kinds[] = {GRAFT_DESK_ASK, GRAFT_DESK_WAITING, GRAFT_DESK_ANSWER, GRAFT_DESK_ROLL,
                        GRAFT_FOREIGN_ADD, GRAFT_FOREIGN_ADDED, GRAFT_FOREIGN_REFUSED};
    CHECK_EQ_U64(test, evplan_system_count(left), evplan_system_count(right));
    CHECK_EQ_U64(test, evplan_instance_count(left, 0), evplan_instance_count(right, 0));
    CHECK_EQ_U64(test, evplan_step_bytes(left, 0), evplan_step_bytes(right, 0));
    for (size_t idx = 0; idx < sizeof kinds / sizeof kinds[0]; idx++) {
        const evplan_kind *lhs = evplan_kind_of(left, 0, kinds[idx]);
        const evplan_kind *rhs = evplan_kind_of(right, 0, kinds[idx]);
        CHECK(test, lhs != NULL && rhs != NULL);
        if (lhs == NULL || rhs == NULL) continue;
        CHECK(test, lhs->entry == rhs->entry);
        CHECK_EQ_U64(test, lhs->handler_count, rhs->handler_count);
        CHECK_EQ_U64(test, lhs->fold_count, rhs->fold_count);
        CHECK_EQ_U64(test, lhs->flags, rhs->flags);
        CHECK_EQ_U64(test, lhs->bound, rhs->bound);
    }
}

static rec_out orig_out;
static rec_out graft_out;

static void check_events_equal(ctest_t *test, const evplan *left, const evplan *right) {
    unsigned char orig_fold[GRAFT_DESK_STATE_BYTES];
    unsigned char graft_fold[GRAFT_DESK_STATE_BYTES];
    run_demo_events(left, &orig_out, orig_fold);
    run_demo_events(right, &graft_out, graft_fold);
    CHECK_EQ_U64(test, orig_out.count, graft_out.count);
    CHECK_EQ_U64(test, orig_out.used, graft_out.used);
    CHECK(test, memcmp(orig_out.kinds, graft_out.kinds, sizeof orig_out.kinds) == 0);
    CHECK(test, memcmp(orig_out.buf, graft_out.buf, orig_out.used) == 0);
    CHECK(test, memcmp(orig_fold, graft_fold, sizeof orig_fold) == 0);
}

static void t_a_second_copy_of_the_demo_system_builds_a_strict_plan(ctest_t *test) {
    evgraft_report greport;
    evwire_report wreport;
    const ev_system *graft_systems[2];
    ev_application graft_app;
    CHECK(test, &evgraft_twin_bundle.ask_entry != &evgraft_app_ask_entry);
    CHECK(test, &evgraft_twin_bundle.add_entry != &evgraft_app_add_entry);
    CHECK_EQ_I64(test, evgraft_kit_graft_twin(&graft_buf, &greport), EVGRAFT_OK);
    CHECK(test, !greport.grown);
    graft_systems[0] = &graft_buf.system;
    graft_systems[1] = &evgraft_app_tally;
    graft_app = (ev_application){.name = "demo", .systems = graft_systems, .system_count = 2,
                                 .routes = evgraft_app_routes, .route_count = 3};
    CHECK_EQ_I64(test, evgraft_kit_build_plan(&orig_plan_box, &evgraft_app_demo, &wreport), EVPLAN_OK);
    CHECK_EQ_I64(test, evgraft_kit_build_plan(&graft_plan_box, &graft_app, &wreport), EVPLAN_OK);
    if (!orig_plan_box.plan.built || !graft_plan_box.plan.built) return;
    check_plans_equal(test, &orig_plan_box.plan, &graft_plan_box.plan);
    check_events_equal(test, &orig_plan_box.plan, &graft_plan_box.plan);
}

static bool in_grown(const void *ptr) {
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t start = (uintptr_t)&grown;
    return addr >= start && addr - start < sizeof grown;
}

static void check_copied_entry(ctest_t *test, const ev_entry *copied) {
    uint8_t want[EVCAT_HASH_BYTES];
    uint8_t have[EVCAT_HASH_BYTES];
    CHECK(test, strcmp(copied->name, "desk.extra") == 0);
    CHECK(test, copied->fields != NULL && copied->tail_fields != NULL);
    CHECK(test, !in_grown(copied));
    CHECK(test, !in_grown(copied->fields));
    CHECK(test, !in_grown(copied->tail_fields));
    CHECK(test, evcat_entry_hash(&grown.extra_entry, want));
    CHECK(test, evcat_entry_hash(copied, have));
    CHECK(test, memcmp(want, have, sizeof want) == 0);
}

static void t_a_grown_catalog_is_reported_and_copies_the_new_entry(ctest_t *test) {
    evgraft_report greport;
    evgraft_drop_report dreport;
    evgraft_range range = {.base = &grown, .bytes = sizeof grown};
    evgraft_rc res;
    evgraft_twin_grow(&grown);
    res = evgraft_kit_graft(&graft_buf, &grown.base.kiosk, &greport);
    CHECK_EQ_I64(test, res, EVGRAFT_OK);
    if (res != EVGRAFT_OK) return;
    CHECK(test, greport.grown);
    CHECK_EQ_U64(test, greport.grown_count, 1);
    check_copied_entry(test, graft_buf.system.subsystems[0].catalog->entries[4]);
    CHECK_EQ_I64(test, evgraft_drop(&graft_buf.system, &range, &dreport), EVGRAFT_OK);
    CHECK_EQ_U64(test, dreport.table_hits, 0);
}

static void t_a_grown_library_of_two_subsystems_is_counted_once(ctest_t *test) {
    static const ev_field fields[] = {{.name = "mark", .scalar = EV_U64, .offset = 0, .count = 1}};
    static const ev_entry fresh = {.name = "roll.fresh", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
                                   .fixed_bytes = 8, .fields = fields, .field_count = 1};
    static const ev_entry *const rows[] = {&grown.base.roll_entry, &fresh};
    static const ev_catalog other = {.name = "kiosk.other", .scope = 2, .entries = rows, .entry_count = 1,
                                     .libraries = grown.base.listed_roll, .library_count = 1};
    ev_subsystem subs[2];
    evgraft_report greport;
    evgraft_twin_grow(&grown);
    grown.base.roll_lib.entries = rows;
    grown.base.roll_lib.entry_count = 2;
    subs[0] = grown.base.kiosk_subs[0];
    subs[1] = (ev_subsystem){.name = "other", .catalog = &other};
    grown.base.kiosk.subsystems = subs;
    grown.base.kiosk.subsystem_count = 2;
    CHECK_EQ_I64(test, evgraft_kit_graft(&graft_buf, &grown.base.kiosk, &greport), EVGRAFT_OK);
    CHECK(test, greport.grown);
    CHECK_EQ_U64(test, greport.grown_count, 2);
}

static void t_evgraft_export_matches_and_refuses_mismatch(ctest_t *test) {
    evgraft_report report;
    evgraft_export bad = evgraft_twin_export;
    CHECK(test, evgraft_export_ok(&evgraft_twin_export));
    CHECK_EQ_I64(test, evgraft_check_export(&evgraft_twin_export, &report), EVGRAFT_OK);
    bad.contract = EVGRAFT_CONTRACT + 1;
    CHECK(test, !evgraft_export_ok(&bad));
    CHECK_EQ_I64(test, evgraft_check_export(&bad, &report), EVGRAFT_EXPORT_MISMATCH);
    bad = evgraft_twin_export;
    bad.system_bytes += 1;
    CHECK_EQ_I64(test, evgraft_check_export(&bad, &report), EVGRAFT_EXPORT_MISMATCH);
    bad.system = NULL;
    CHECK_EQ_I64(test, evgraft_check_export(&bad, &report), EVGRAFT_ARG);
}

static void t_every_number_that_differs_is_refused(ctest_t *test) {
    enum { NUMBERS = offsetof(evgraft_export, system) / sizeof(uint32_t) };
    for (uint32_t place = 0; place < NUMBERS; place++) {
        uint32_t numbers[NUMBERS];
        evgraft_report report;
        evgraft_export bad = evgraft_twin_export;
        memcpy(numbers, &bad, sizeof numbers);
        numbers[place] /= 2u;
        memcpy(&bad, numbers, sizeof numbers);
        CHECK_EQ_I64(test, evgraft_check_export(&bad, &report), EVGRAFT_EXPORT_MISMATCH);
    }
}

CTEST_SUITE("evgraft_plan",
            {"a_second_copy_of_the_demo_system_builds_a_strict_plan",
             t_a_second_copy_of_the_demo_system_builds_a_strict_plan},
            {"a_grown_catalog_is_reported_and_copies_the_new_entry",
             t_a_grown_catalog_is_reported_and_copies_the_new_entry},
            {"a_grown_library_of_two_subsystems_is_counted_once",
             t_a_grown_library_of_two_subsystems_is_counted_once},
            {"evgraft_export_matches_and_refuses_mismatch", t_evgraft_export_matches_and_refuses_mismatch},
            {"every_number_that_differs_is_refused", t_every_number_that_differs_is_refused})
