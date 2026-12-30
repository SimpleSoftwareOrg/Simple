#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

static evgraft_kit_buf buf;
static evgraft_twin_data twin;

static const ev_entry *known(const ev_entry *entry) {
    return evgraft_entry_known(evgraft_app_systems, 2, entry);
}

static void t_an_entry_of_the_file_leads_to_the_one_of_the_program(ctest_t *test) {
    CHECK(test, known(&evgraft_twin_bundle.add_entry) == &evgraft_app_add_entry);
    CHECK(test, known(&evgraft_twin_bundle.ask_entry) == &evgraft_app_ask_entry);
    CHECK(test, known(&ev_rt_started_entry) == &ev_rt_started_entry);
}

static void t_an_entry_that_is_unknown_or_has_another_layout_leads_nowhere(ctest_t *test) {
    ev_entry strange;
    evgraft_twin_copy(&twin);
    strange = twin.ask_entry;
    strange.name = "desk.strange";
    CHECK(test, known(NULL) == NULL);
    CHECK(test, known(&strange) == NULL);
    twin.ask_fields[1].name = "sum";
    CHECK(test, known(&twin.ask_entry) == NULL);
    CHECK(test, evgraft_entry_known(NULL, 1, &evgraft_twin_bundle.add_entry) == NULL);
}

static evgraft_rc graft_into(bool state_is_zero) {
    evgraft_report report;
    evgraft_args args = {.foreign = &evgraft_twin_bundle.kiosk, .apps = evgraft_app_systems, .app_count = 2,
                         .table_mem = buf.table, .table_bytes = sizeof buf.table, .state_mem = buf.state,
                         .state_bytes = sizeof buf.state, .state_is_zero = state_is_zero};
    return evgraft_graft(&buf.system, &args, &report);
}

static uint32_t kept_marks(void) {
    uint32_t marks = 0;
    for (size_t index = 0; index < sizeof buf.state; index++) marks += buf.state[index] == EVGRAFT_KIT_SENTINEL;
    return marks;
}

static void t_zero_memory_is_not_written_again(ctest_t *test) {
    uint32_t cleared;
    evgraft_kit_fill(&buf);
    CHECK_EQ_I64(test, graft_into(false), EVGRAFT_OK);
    cleared = kept_marks();
    evgraft_kit_fill(&buf);
    CHECK_EQ_I64(test, graft_into(true), EVGRAFT_OK);
    CHECK(test, kept_marks() >= cleared + GRAFT_DESK_STATE_BYTES);
    CHECK(test, buf.system.shared != NULL || buf.system.subsystems != NULL);
}

CTEST_SUITE("evgraft_known",
            {"an_entry_of_the_file_leads_to_the_one_of_the_program", t_an_entry_of_the_file_leads_to_the_one_of_the_program},
            {"an_entry_that_is_unknown_or_has_another_layout_leads_nowhere", t_an_entry_that_is_unknown_or_has_another_layout_leads_nowhere},
            {"zero_memory_is_not_written_again", t_zero_memory_is_not_written_again})
