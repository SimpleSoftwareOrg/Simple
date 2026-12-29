#include "lib/drv/https/tests/store_kit.h"

keystore https_kit_store;
made_store https_kit_made;

static uint32_t write_nothing(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    (void)news;
    (void)bytes;
    (void)capacity;
    return 0;
}

bool https_kit_start(const keybook_rule *rules, size_t count, const char *credentials) {
    keystore_config config = {.host = &https_fx_host, .sys = &made_sys, .sys_context = &https_kit_made,
                              .mono = simclock_port(&https_fx_clock), .wall = simclock_wall_port(&https_fx_clock),
                              .socket = core_str_from_cstr("/made/up/store.sock"), .folder = core_str_from_cstr("posting"),
                              .role = core_str_from_cstr(made_role), .secret = core_str_from_cstr(made_secret),
                              .rules = rules, .rule_count = count, .events = {.write = write_nothing}};
    https_fx_keystore = &https_kit_store;
    if (!fx_start_with(credentials)) return false;
    made_store_init(&https_kit_made, &https_fx_clock);
    return keystore_init(&https_kit_store, &config);
}

bool https_kit_nothing_held(const char *key) {
    const core_str_t value = https_fx_text(key);
    if (fx_driver_holds(value) || fx_logged(value) || fx_stored_holds(value)) return false;
    if (fx_driver.used_count != 0 || fx_driver.fetched_count != 0) return false;
    return !fx_holds_run((const unsigned char *)&https_kit_store, sizeof https_kit_store, value) && fx_index_zero() && fx_work_zero();
}
