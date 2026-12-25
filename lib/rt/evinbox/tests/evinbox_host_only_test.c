#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"
#include "lib/rt/evplan/src/evplan_internal.h"

static const kit_shape SHAPE = {.inbox_bytes = 256, .inbox_inputs = 8, .text_max = 64};

static const uint16_t HOST_KINDS[] = {KIT_DONE, KIT_TICK};

enum { HOST_KIND_COUNT = sizeof HOST_KINDS / sizeof HOST_KINDS[0] };

static evinbox inbox;
static evplan marked;

static void mark_kinds(ctest_t *test) {
    evplan_work work = {.plan = &marked, .placing = false, .broken = false};
    marked = *inbox.plan;
    evplan_mark_host_only(&work, 0, HOST_KINDS, HOST_KIND_COUNT);
    CHECK(test, !work.broken);
}

static void expect_host_only(ctest_t *test, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(inbox.plan, 0, kind);
    unsigned char payload[KIT_TICK_BYTES];
    evinbox_entry entry = {.kind = kind, .payload = payload};
    entry.len = kit_tick(payload, 1);
    CHECK(test, row != NULL && (row->flags & EVPLAN_INPUT) != 0);
    CHECK(test, row != NULL && (row->flags & EVPLAN_HOST_ONLY) != 0);
    kit_snapshot(&inbox);
    CHECK_EQ_I64(test, evinbox_push(&inbox, &entry), EVINBOX_NOT_INPUT);
    CHECK(test, kit_unchanged(&inbox));
}

static void t_a_host_only_kind_is_an_input_and_nobody_can_send_it(ctest_t *test) {
    CHECK(test, evinbox_kit_open(&inbox, kit_storage_open(256), &SHAPE));
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    mark_kinds(test);
    for (uint16_t index = 0; index < HOST_KIND_COUNT; index++) expect_host_only(test, HOST_KINDS[index]);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 5, 'x'), EVINBOX_OK);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 2);
}

CTEST_SUITE("evinbox_host_only",
            {"a_host_only_kind_is_an_input_and_nobody_can_send_it",
             t_a_host_only_kind_is_an_input_and_nobody_can_send_it})
