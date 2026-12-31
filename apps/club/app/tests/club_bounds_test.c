#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"

enum { UNCHANGED_KINDS = 940, SEND_BYTES = 229376 };

static const uint64_t unchanged_sum = 13275697964389078352u;

static club_bench bench;
static evwire_report report;
static bool sends_rows[CLUB_PLAN_KINDS];

static uint16_t emitted_kind(const evplan_instance *instance, const ev_emit *emit) {
    uint16_t slot = emit->kind % EV_SCOPE_KINDS;
    if (emit->kind / EV_SCOPE_KINDS != EV_SCOPE_SLOT) return emit->kind;
    return slot < EV_MAX_SLOTS ? instance->slots[slot] : EV_NO_KIND;
}

static bool emit_sends(const evplan_instance *instance, const ev_emit *emit) {
    const evplan_kind *target = evplan_kind_of(&bench.plan, instance->system, emitted_kind(instance, emit));
    if (instance->module == &declare_module && emit->entry == &declare_row_entry) return true;
    return target != NULL && sends_rows[target - bench.plan.tables.kinds];
}

static bool handler_sends(uint16_t system, const evplan_ref *ref) {
    const evplan_instance *instance = evplan_instance_at(&bench.plan, system, ref->instance);
    const ev_handler *handler = &instance->module->handlers[ref->row];
    for (uint16_t index = 0; index < handler->emit_count; index++) {
        if (emit_sends(instance, &handler->emits[index])) return true;
    }
    return false;
}

static bool kind_sends(uint16_t system, const evplan_kind *kind) {
    for (uint32_t index = 0; index < kind->handler_count; index++) {
        if (handler_sends(system, evplan_ref_at(&bench.plan, kind->handlers + index))) return true;
    }
    return false;
}

static uint32_t kinds_from(uint16_t system) {
    return bench.plan.systems[system].first_kind[0];
}

static uint32_t kinds_until(uint16_t system) {
    return system + 1u < bench.plan.system_count ? kinds_from(system + 1u) : CLUB_PLAN_KINDS;
}

static bool mark_kinds(void) {
    bool more = false;
    for (uint16_t system = 0; system < bench.plan.system_count; system++) {
        for (uint32_t index = kinds_from(system); index < kinds_until(system); index++) {
            if (sends_rows[index] || !kind_sends(system, &bench.kinds[index])) continue;
            sends_rows[index] = true;
            more = true;
        }
    }
    return more;
}

static void t_every_kind_that_sends_no_declare_row_keeps_its_bound(ctest_t *test) {
    uint64_t sum = 0;
    uint32_t kinds = 0;
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    while (mark_kinds()) continue;
    for (uint32_t index = 0; index < CLUB_PLAN_KINDS; index++) {
        if (sends_rows[index]) continue;
        sum = sum * 31u + bench.kinds[index].bound;
        kinds++;
    }
    (void)printf("%u of %d kinds send no declare row\n", (unsigned)kinds, CLUB_PLAN_KINDS);
    (void)printf("their sum is %llu\n", (unsigned long long)sum);
    CHECK_EQ_U64(test, kinds, UNCHANGED_KINDS);
    CHECK_EQ_U64(test, sum, unchanged_sum);
}

static void t_the_steps_that_send_rows_fit_their_systems(ctest_t *test) {
    club_bench_describe(&bench);
    CHECK_EQ_U64(test, club_bench_build(&bench, EVWIRE_STRICT, &report), EVPLAN_OK);
    for (uint16_t system = 0; system < bench.plan.system_count; system++) {
        uint64_t started = evplan_step_bound(&bench.plan, system, EV_KIND_STARTED, false);
        (void)printf("system %u: a start is at most %llu of %u bytes\n", (unsigned)system + 1u, (unsigned long long)started,
                     (unsigned)evplan_step_bytes(&bench.plan, system));
        CHECK(test, started + EV_STEP_REFUSAL_BYTES <= evplan_step_bytes(&bench.plan, system));
    }
}

static uint32_t rows_of(const declare_table *table, uint8_t kind) {
    if (kind == DECLARE_TOOL) return table->tool_count;
    if (kind == DECLARE_FAMILY) return table->family_count;
    if (kind == DECLARE_ACTION) return table->action_count;
    if (kind == DECLARE_ENDPOINT) return table->endpoint_count;
    return table->server != NULL ? 1u : 0u;
}

static uint32_t table_bytes(const declare_table *table) {
    uint32_t bytes = 0;
    for (uint8_t kind = DECLARE_TOOL; kind <= DECLARE_ENDPOINT; kind++) {
        for (uint32_t row = 0; row < rows_of(table, kind); row++) {
            bytes += DECLARE_ROW_BYTES + declare_wire_bytes(table, (declare_ref){.row_kind = kind, .reserved = 0, .row = (uint16_t)row});
        }
    }
    return bytes;
}

static void t_every_table_of_the_club_fits_one_step(ctest_t *test) {
    uint32_t largest = 0;
    uint32_t together = 0;
    for (uint32_t index = 0; index < CLUB_TABLES; index++) {
        uint32_t bytes = table_bytes(club_tables[index]);
        CHECK(test, bytes > 0u && bytes <= SEND_BYTES);
        largest = bytes > largest ? bytes : largest;
        together += bytes;
    }
    (void)printf("the largest of %d tables takes %u of %d bytes, all together %u\n", CLUB_TABLES, (unsigned)largest, SEND_BYTES, (unsigned)together);
}

CTEST_SUITE("club_bounds",
            {"every_kind_that_sends_no_declare_row_keeps_its_bound", t_every_kind_that_sends_no_declare_row_keeps_its_bound},
            {"the_steps_that_send_rows_fit_their_systems", t_the_steps_that_send_rows_fit_their_systems},
            {"every_table_of_the_club_fits_one_step", t_every_table_of_the_club_fits_one_step})
