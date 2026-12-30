#include "ctest/ctest.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/system/posting_file.h"
#include "systems/posting/system/posting_system.h"

typedef struct place {
    const ev_module *module;
    uint16_t slot;
    uint16_t instance;
} place;

static bool holds(const ev_system *system, const place *wanted) {
    if (wanted->slot > system->subsystem_count) return false;
    const ev_subsystem *subsystem = &system->subsystems[wanted->slot - 1];
    return wanted->instance < subsystem->instance_count && subsystem->instances[wanted->instance].module == wanted->module;
}

static void check_place(ctest_t *test, const place *wanted) {
    CHECK(test, holds(&posting_system, wanted));
    CHECK(test, holds(&posting_file_system, wanted));
}

static void t_the_content_is_at_its_place(ctest_t *test) {
    CHECK(test, POSTING_SHARED_CONTENT_AT < posting_system.shared_count);
    CHECK(test, POSTING_SHARED_CONTENT_AT < posting_file_system.shared_count);
    CHECK(test, posting_system.shared[POSTING_SHARED_CONTENT_AT].module == &posting_content_module);
    CHECK(test, posting_file_system.shared[POSTING_SHARED_CONTENT_AT].module == &posting_content_module);
}

static void t_the_notices_are_at_their_place(ctest_t *test) {
    check_place(test, &(place){.module = &notices_module, .slot = POSTING_EDITORIAL_SLOT, .instance = POSTING_EDITORIAL_NOTICES_AT});
}

static void t_the_sender_is_at_its_place(ctest_t *test) {
    check_place(test, &(place){.module = &chan_sync_module, .slot = POSTING_CHANNELS_SLOT, .instance = POSTING_CHANNELS_SYNC_AT});
}

static void t_the_setup_of_the_channels_is_at_its_place(ctest_t *test) {
    check_place(test, &(place){.module = &chan_setup_module, .slot = POSTING_CHANNELS_SLOT, .instance = POSTING_CHANNELS_SETUP_AT});
}

static void t_the_keys_are_at_their_place(ctest_t *test) {
    check_place(test, &(place){.module = &chan_keys_module, .slot = POSTING_CHANNELS_SLOT, .instance = POSTING_CHANNELS_KEYS_AT});
}

CTEST_SUITE("posting_places",
            {"the_content_is_at_its_place", t_the_content_is_at_its_place},
            {"the_notices_are_at_their_place", t_the_notices_are_at_their_place},
            {"the_sender_is_at_its_place", t_the_sender_is_at_its_place},
            {"the_setup_of_the_channels_is_at_its_place", t_the_setup_of_the_channels_is_at_its_place},
            {"the_keys_are_at_their_place", t_the_keys_are_at_their_place})
