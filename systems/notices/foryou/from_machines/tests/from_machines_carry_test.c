#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/notices/foryou/from_machines/tests/from_machines_kit.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

static uint8_t out_bytes[FROM_MACHINES_RAISE_MAX];
static from_machines_out out;
static from_machines_view view;

static from_machines_meta full_meta(void) {
    return (from_machines_meta){.source = 90377, .person = 11, .project = 12, .place = 13, .holds_up = 14,
                                .since_us = 15, .source_system = 9, .holds_up_known = true};
}

static void check_carried(ctest_t *test, from_machines_result got, uint8_t opens, uint64_t number) {
    CHECK_EQ_U64(test, got, FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view));
    CHECK_EQ_U64(test, view.raise.source, 90377);
    CHECK_EQ_U64(test, view.raise.source_system, 9);
    CHECK_EQ_U64(test, view.raise.person, 11);
    CHECK_EQ_U64(test, view.raise.project, 12);
    CHECK_EQ_U64(test, view.raise.place, 13);
    CHECK_EQ_U64(test, view.raise.holds_up, 14);
    CHECK_EQ_U64(test, view.raise.facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN, 0);
    CHECK_EQ_U64(test, view.raise.opens, opens);
    CHECK_EQ_U64(test, view.raise.opens_number, number);
}

static void t_a_raise_carries_its_source_and_what_it_opens(ctest_t *test) {
    from_machines_meta meta = full_meta();
    from_machines_disk_fact disk = {.machine = 5, .root = 1, .verdict = FILLRULE_LOW};
    from_machines_node_fact node = {.event = {.node = 6, .health = NODEWORK_AWAY}};
    from_machines_proc_fact proc = {.event = {.run_id = 88, .request_seq = 2, .reason = PROC_UNKNOWN_AGAIN}};
    from_machines_copies_fact copies = {.list = 2, .copies = 1};
    from_machines_capacity_fact cap = {.resource = FROM_MACHINES_RESOURCE_DISK};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    check_carried(test, from_machines_disk(&meta, &disk, &out), NOTICE_KINDS_OPEN_MACHINE, 5);
    check_carried(test, from_machines_node_changed(&meta, &node, &out), NOTICE_KINDS_OPEN_MACHINE, 6);
    check_carried(test, from_machines_proc_unknown(&meta, &proc, &out), NOTICE_KINDS_OPEN_RUN, 88);
    proc.machine = 7;
    proc.count = 2;
    proc.at_us = 1000;
    proc.begin_us = 1000;
    proc.machine_away = true;
    check_carried(test, from_machines_proc_unknown(&meta, &proc, &out), NOTICE_KINDS_OPEN_MACHINE, 7);
    check_carried(test, from_machines_copies(&meta, &copies, &out), NOTICE_KINDS_OPEN_NONE, 0);
    check_carried(test, from_machines_capacity(&meta, &cap, &out), NOTICE_KINDS_OPEN_NONE, 0);
    resilience_event_aside aside = {.seq = 1207, .list = 2, .deaths = 2, .system = 1, .state = RESILIENCE_EVENT_PUT_ASIDE};
    check_carried(test, from_machines_event_aside(&meta, &aside, &out), NOTICE_KINDS_OPEN_NONE, 0);
    resilience_act_unknown act = {.seq = 812, .list = 2, .system = 1, .kind = RESILIENCE_ACT_NEVER, .project = 21};
    check_carried(test, from_machines_act_unknown(&meta, &act, &out), NOTICE_KINDS_OPEN_NONE, 0);
}

static void t_an_over_carries_its_source(ctest_t *test) {
    from_machines_meta meta = full_meta();
    from_machines_copies_fact copies = {.list = 2, .copies = 2};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_OVER);
    CHECK(test, from_machines_kit_read_over(&out, &view));
    CHECK_EQ_U64(test, view.over.source, 90377);
    CHECK_EQ_U64(test, view.over.source_system, 9);
    CHECK_EQ_U64(test, view.over.person, 11);
}

static void t_what_holds_up_is_not_known_without_a_figure(ctest_t *test) {
    from_machines_meta meta = from_machines_kit_meta(1);
    from_machines_copies_fact copies = {.list = 2, .copies = 1};
    from_machines_kit_out(&out, out_bytes, sizeof out_bytes);
    CHECK_EQ_U64(test, from_machines_copies(&meta, &copies, &out), FROM_MACHINES_RAISE);
    CHECK(test, from_machines_kit_read_raise(&out, &view));
    CHECK_EQ_U64(test, view.raise.facts & NOTICE_FACT_HOLDS_UP_NOT_KNOWN, NOTICE_FACT_HOLDS_UP_NOT_KNOWN);
}

CTEST_SUITE("from_machines_carry",
            {"a_raise_carries_its_source_and_what_it_opens", t_a_raise_carries_its_source_and_what_it_opens},
            {"an_over_carries_its_source", t_an_over_carries_its_source},
            {"what_holds_up_is_not_known_without_a_figure", t_what_holds_up_is_not_known_without_a_figure})
