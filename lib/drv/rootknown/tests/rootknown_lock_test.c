#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/drv/rootknown/rootknown.h"
#include "lib/drv/rootknown/rootknown_lock.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/export/catalog/export_catalog.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/rt/evcat/evcat.h"

static bool is_known(const ev_entry *entry) {
    const ev_catalog *known = root_known_system.foreign;
    for (uint16_t index = 0; index < known->entry_count; index++) {
        if (known->entries[index] == entry) return true;
    }
    return false;
}

static void t_the_known_events_have_the_layout_of_their_lock(ctest_t *test) {
    evcat_report report;
    evcat_lock_report locked;
    CHECK_EQ_I64(test, evcat_check(root_known_system.foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(root_known_system.foreign, rootknown_lock, rootknown_lock_len, &locked), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, locked.expected, "");
}

static void t_every_event_that_a_driver_can_speak_is_known(ctest_t *test) {
    static const ev_catalog *const spoken[] = {&clock_library, &export_library, &hooks_library, &http_library, &io_library, &outcall_library, &upload_library};
    uint32_t count = 0;
    for (size_t index = 0; index < sizeof spoken / sizeof spoken[0]; index++) {
        for (uint16_t row = 0; row < spoken[index]->entry_count; row++) CHECK(test, is_known(spoken[index]->entries[row]));
        count += spoken[index]->entry_count;
    }
    CHECK_EQ_U64(test, count, root_known_system.foreign->entry_count);
}

CTEST_SUITE("rootknown",
            {"the_known_events_have_the_layout_of_their_lock", t_the_known_events_have_the_layout_of_their_lock},
            {"every_event_that_a_driver_can_speak_is_known", t_every_event_that_a_driver_can_speak_is_known})
