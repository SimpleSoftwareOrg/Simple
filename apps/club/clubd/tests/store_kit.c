#include "apps/club/clubd/tests/store_kit.h"

#include "apps/club/clubd/tests/posts_kit.h"
#include "lib/base/core/buf.h"

enum { STORE_KIT_LINES_BYTES = 2048, STORE_KIT_SETTLE_MS = KEYSTORE_KEYS_EVERY_MS + 90000 };

made_store store_kit_made;
static char store_kit_lines[STORE_KIT_LINES_BYTES];

static const char *const store_kit_names[MADE_ENTRIES] = {"telegram-bot-token-test", "telegram-bot-token", "telegram-staff-bot-token"};

static void store_kit_before(void) {
    made_store_init(&store_kit_made, &clubd_kit_sim.clock);
    for (uint32_t index = 0; index < MADE_ENTRIES; index++) {
        store_kit_made.entries[index] = (made_entry){.path = store_kit_names[index], .value = keys_kit_first, .version = 1, .there = true};
    }
    clubd_kit_sim.world.local = &made_sys;
    clubd_kit_sim.world.local_context = &store_kit_made;
}

bool store_kit_club(const char *more) {
    const char *const parts[] = {"KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE=", made_role, "\nKEYSTORE_SECRET=", made_secret,
                                 "\n", keys_kit_lines, more};
    core_buf_t text;
    if (!core_buf_init(&text, store_kit_lines, sizeof store_kit_lines)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&text, core_str_from_cstr(parts[index]));
    if (core_buf_overflow(&text)) return false;
    keys_kit_before = store_kit_before;
    bool ready = posts_kit_club(store_kit_lines);
    keys_kit_before = NULL;
    return ready && store_kit_settle();
}

bool store_kit_settle(void) {
    return hostsim_run_for(&clubd_kit_sim, STORE_KIT_SETTLE_MS) == HOSTSIM_RUNNING;
}
