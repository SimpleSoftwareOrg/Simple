#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/call.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/screenbook/screenbook.h"
#include "lib/rt/evwire/evwire.h"
#include "systems/screens/book/catalog/screens_catalog.h"
#include "systems/screens/book/screens_ask/screens_ask.h"
#include "systems/screens/book/screens_people/screens_people.h"
#include "systems/screens/foreign/screens_foreign.h"
#include "systems/screens/system/screens_system.h"

static evwire_report report;

static void t_the_system_has_its_parts(ctest_t *test) {
    static const ev_module *const modules[SCREENS_BOOK_INSTANCES] = {&screenbook_module, &screens_ask_module, &declare_module, &call_9_module};
    CHECK_EQ_STR(test, screens_system.name, "screens");
    CHECK_EQ_U64(test, SCREENS_SYSTEM_NUMBER, 9);
    CHECK_EQ_U64(test, screens_system.subsystem_count, 1);
    CHECK_EQ_STR(test, screens_system.subsystems[0].name, "book");
    CHECK(test, screens_system.subsystems[0].catalog == &screens_catalog);
    CHECK_EQ_U64(test, screens_system.subsystems[0].instance_count, SCREENS_BOOK_INSTANCES);
    for (uint16_t index = 0; index < SCREENS_BOOK_INSTANCES; index++) {
        CHECK(test, screens_system.subsystems[0].instances[index].module == modules[index]);
    }
    CHECK(test, screens_system.foreign == &screens_foreign);
    CHECK(test, screens_system.shared_count == 1 && screens_system.shared[0].module == &screens_people_module);
}

static void t_it_declares_its_tools_and_nothing_else(ctest_t *test) {
    const declare_state *declared = screens_system.subsystems[0].instances[2].initial;
    CHECK(test, declared->table.tools == screens_rows);
    CHECK_EQ_U64(test, declared->table.tool_count, SCREENS_TOOLS);
    CHECK_EQ_U64(test, declared->table.family_count + declared->table.action_count, 0);
    CHECK_EQ_U64(test, declared->progress.own.system, SCREENS_SYSTEM_NUMBER);
    CHECK_EQ_U64(test, declared->progress.own.slot, SCREENS_BOOK_SLOT);
}

static void t_the_bench_wiring_is_sound(ctest_t *test) {
    static const ev_system *const systems[] = {&screens_system};
    static const ev_application alone = {.name = "alone", .systems = systems, .system_count = 1};
    evwire_args args = {.application = &alone, .mode = EVWIRE_BENCH};
    CHECK_EQ_U64(test, evwire_check(&args, &report), EVWIRE_OK);
    CHECK_EQ_U64(test, report.kind, EVWIRE_NONE);
}

CTEST_SUITE("screens_system", {"the_system_has_its_parts", t_the_system_has_its_parts},
            {"it_declares_its_tools_and_nothing_else", t_it_declares_its_tools_and_nothing_else},
            {"the_bench_wiring_is_sound", t_the_bench_wiring_is_sound})
