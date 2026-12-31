#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/src/keyserve_internal.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static keyserve keyserve_spare;
static keyserve_config keyserve_setup;
static secrets keyserve_wide_store;
static keybook_rule keyserve_wide_rules[KEYBOOK_KEYS];
static char keyserve_wide_names[KEYBOOK_KEYS][4];
static char keyserve_wide_text[KEYBOOK_TEXT_MAX + 1];

static bool keyserve_starts_with_origin(const char *origin) {
    keyserve_config config = keyserve_kit_config();
    config.signin.site.origin = core_str_from_cstr(origin);
    return keyserve_init(&keyserve_spare, &config);
}

static void keyserve_a_whole_setup_starts(ctest_t *test) {
    keyserve_config config = keyserve_kit_config();
    CHECK(test, keyserve_kit_boot());
    CHECK(test, keyserve_init(&keyserve_spare, &config));
    CHECK_EQ_U64(test, keyserve_spare.address_len, 29);
    CHECK(test, !keyserve_init(NULL, &config));
    CHECK(test, !keyserve_init(&keyserve_spare, NULL));
}

static ports_random_err_t keyserve_draw_nothing(void *context, void *bytes, size_t len) {
    const ports_random_err_t *result = context;
    memset(bytes, 0, len);
    return *result;
}

__attribute__((noinline)) static bool taken_with(ports_random_t random) {
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.random = random;
    return keyserve_init(&keyserve_spare, &keyserve_setup);
}

static void keyserve_no_page_without_a_random_run(ctest_t *test) {
    static const ports_random_ops_t draws = {.fill = keyserve_draw_nothing};
    static ports_random_err_t result;
    drv port = keyserve_driver(&keyserve_spare);
    drv_turn turn = {.starts = 1, .accept = true, .low_space = false, .away_ms = 0};
    const ports_random_t draw = {.ops = &draws, .ctx = &result};
    CHECK(test, !taken_with((ports_random_t){.ops = NULL, .ctx = NULL}));
    result = PORTS_RANDOM_OK;
    CHECK(test, !taken_with(draw));
    result = PORTS_RANDOM_E_FAIL;
    CHECK(test, !taken_with(draw));
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, keyserve_spare.starts, 0);
}

static uint32_t init_known(const void *context, uint32_t number) {
    (void)context;
    (void)number;
    return 0;
}

static core_str_t init_page(const void *context) {
    (void)context;
    return (core_str_t){NULL, 0};
}

static uint32_t init_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity) {
    (void)news;
    (void)bytes;
    (void)capacity;
    return 0;
}

static uint32_t init_page_event(core_str_t address, unsigned char *bytes, uint32_t capacity) {
    (void)address;
    (void)bytes;
    (void)capacity;
    return 0;
}

static bool init_valid(uint16_t kind, const unsigned char *bytes, uint32_t len) {
    (void)kind;
    (void)bytes;
    (void)len;
    return false;
}

static const keyserve_asks_ops init_no_owner = {.known = init_known, .page = init_page};
static const keyserve_events_ops init_no_changed = {.page = init_page_event, .valid = init_valid};
static const keyserve_events_ops init_no_valid = {.changed = init_changed, .page = init_page_event};

static void keyserve_check_missing_events(ctest_t *test) {
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.events.ops = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup.events.ops = &init_no_changed;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup.events.ops = &init_no_valid;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
}

static void keyserve_a_missing_part_does_not_start(ctest_t *test) {
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.host = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.store = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.wall.ops = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.asks.ops = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup.asks.ops = &init_no_owner;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.signin.keys = NULL;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_check_missing_events(test);
}

static void keyserve_a_wrong_part_does_not_start(ctest_t *test) {
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.rule_count = 0;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.style.len = 0;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.events.page_kind = keyserve_setup.events.changed_kind;
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.signin.site.token.audience = (core_str_t){NULL, 0};
    CHECK(test, !keyserve_init(&keyserve_spare, &keyserve_setup));
}

static void keyserve_an_origin_is_https_and_a_bare_host(ctest_t *test) {
    static char wide[256];
    CHECK(test, keyserve_kit_boot());
    CHECK(test, keyserve_starts_with_origin("https://keys.example.com"));
    CHECK(test, !keyserve_starts_with_origin("http://keys.example.com"));
    CHECK(test, !keyserve_starts_with_origin("https://"));
    CHECK(test, !keyserve_starts_with_origin("https://keys.example.com/"));
    CHECK(test, !keyserve_starts_with_origin("https://keys example.com"));
    memset(wide, 'a', 252);
    memcpy(wide, "https://", 8);
    CHECK(test, !keyserve_starts_with_origin(wide));
    wide[251] = 0;
    CHECK(test, keyserve_starts_with_origin(wide));
    CHECK_EQ_U64(test, keyserve_spare.address_len, 256);
}

static void keyserve_fill_table(void) {
    memset(keyserve_wide_text, '"', KEYBOOK_TEXT_MAX);
    for (uint32_t index = 0; index < KEYBOOK_KEYS; index++) {
        keybook_rule *rule = &keyserve_wide_rules[index];
        keyserve_wide_names[index][0] = 'K';
        keyserve_wide_names[index][1] = (char)('A' + index / 16);
        keyserve_wide_names[index][2] = (char)('A' + index % 16);
        *rule = (keybook_rule){.number = index + 1u, .form = KEYBOOK_FORM_SHORT_SECRET, .account = KEYBOOK_ACCOUNT_NONE,
                               .name = keyserve_wide_names[index], .service = keyserve_wide_text, .title = keyserve_wide_text,
                               .hint = keyserve_wide_text};
    }
}

static bool keyserve_open_wide_store(void) {
    static char why_memory[256];
    core_buf_t why;
    secrets_keys_config config = {.dir = simfs_port(&keyserve_kit_key_disk), .file = core_str_from_cstr("wide.book"),
                                  .random = keyserve_kit_store.keys.config.random, .rules = keyserve_wide_rules,
                                  .rule_count = KEYBOOK_KEYS};
    return core_buf_init(&why, why_memory, sizeof why_memory) &&
           secrets_keys_open(&keyserve_wide_store, &config, &why) == SECRETS_OK;
}

static void keyserve_the_longest_table_fits_one_answer(ctest_t *test) {
    static char text_memory[KEYSERVE_TEXT_BYTES];
    keyserve_slot *slot = &keyserve_spare.slots[0];
    core_buf_t text;
    CHECK(test, keyserve_kit_boot());
    keyserve_fill_table();
    CHECK(test, keyserve_open_wide_store());
    keyserve_setup = keyserve_kit_config();
    keyserve_setup.store = &keyserve_wide_store;
    keyserve_setup.rules = keyserve_wide_rules;
    keyserve_setup.rule_count = KEYBOOK_KEYS;
    CHECK(test, keyserve_init(&keyserve_spare, &keyserve_setup));
    memset(slot->email, '"', sizeof slot->email - 1u);
    CHECK(test, core_buf_init(&text, text_memory, sizeof text_memory));
    CHECK(test, keyserve_list_write(&keyserve_spare, slot, &text));
    CHECK(test, core_buf_len(&text) > 32 * 3 * 160);
    CHECK(test, core_buf_len(&text) + 32 * (3 * 20 + 8) < sizeof text_memory);
}

static void keyserve_an_idle_driver_sleeps_and_a_waiting_one_does_not(ctest_t *test) {
    drv port = keyserve_driver(&keyserve_kit_driver);
    CHECK(test, keyserve_kit_boot());
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 10);
    CHECK(test, keyserve_kit_settle(6));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 50);
    CHECK(test, keyserve_kit_connect("G", 1) != NULL && keyserve_kit_settle(1));
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), 10);
    CHECK(test, port.ops->take(port.self, NULL) && !port.ops->busy(port.self));
}

CTEST_SUITE("keyserve_init", {"a_whole_setup_starts", keyserve_a_whole_setup_starts},
            {"a_missing_part_does_not_start", keyserve_a_missing_part_does_not_start},
            {"no_page_without_a_random_run", keyserve_no_page_without_a_random_run},
            {"a_wrong_part_does_not_start", keyserve_a_wrong_part_does_not_start},
            {"an_origin_is_https_and_a_bare_host", keyserve_an_origin_is_https_and_a_bare_host},
            {"the_longest_table_fits_one_answer", keyserve_the_longest_table_fits_one_answer},
            {"an_idle_driver_sleeps_and_a_waiting_one_does_not", keyserve_an_idle_driver_sleeps_and_a_waiting_one_does_not})
