#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/src/posting_key_look.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { KEY_LOOK_CHANNEL = 2 };

static posting_bench look_bench;

static posting_key_look look_at(ctest_t *test, uint32_t number) {
    posting_key_look look;
    CHECK(test, posting_key_look_of(&posting_system, number, &look));
    return look;
}

static void look_holds(ctest_t *test, uint32_t number, uint8_t held) {
    CHECK_EQ_U64(test, look_at(test, number).held, held);
}

static void see_store(ctest_t *test, const channels_store_seen *seen) {
    CHECK_EQ_I64(test, posting_bench_step(&look_bench, CHANNELS_STORE_SEEN, seen, sizeof *seen), EVSTEP_DONE);
}

static void open_a_channel(ctest_t *test, uint8_t switch_on) {
    const e2e_chan_spec chan = {.channel = KEY_LOOK_CHANNEL, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 0u};
    CHECK(test, e2e_open(&look_bench));
    CHECK_EQ_I64(test, e2e_set_channel(&look_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&look_bench, KEY_LOOK_CHANNEL, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&look_bench, KEY_LOOK_CHANNEL, switch_on), EVSTEP_DONE);
}

static void t_without_a_store_nothing_is_known(ctest_t *test) {
    posting_key_look look;
    open_a_channel(test, 0u);
    look = look_at(test, POSTING_KEYS_TELEGRAM_BOT_LIVE);
    CHECK_EQ_U64(test, look.store, POSTING_KEY_STORE_NONE);
    CHECK_EQ_U64(test, look.held, POSTING_KEY_HELD_NOT_KNOWN);
    CHECK_EQ_U64(test, look.has_channel, 1);
    CHECK_EQ_U64(test, look.channel_on, 0);
    CHECK_EQ_U64(test, look.post_waits, 0);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_TEST).has_channel, 0);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_STAFF).has_channel, 0);
    CHECK(test, !posting_key_look_of(&posting_system, 0u, &look));
    CHECK(test, !posting_key_look_of(&posting_system, 33u, &look));
}

static void t_the_look_follows_the_store(ctest_t *test) {
    static const channels_store_seen open = {.at_utc = 1800000000, .state = 1u, .held = {1u, 2u, 3u}};
    static const channels_store_seen locked = {.at_utc = 1800000060, .state = 2u};
    open_a_channel(test, 1u);
    see_store(test, &open);
    look_holds(test, 1u, POSTING_KEY_HELD_THERE);
    look_holds(test, 2u, POSTING_KEY_HELD_MISSING);
    CHECK_EQ_U64(test, look_at(test, 2u).channel_on, 1);
    look_holds(test, 3u, POSTING_KEY_HELD_UNUSABLE);
    see_store(test, &locked);
    CHECK_EQ_U64(test, look_at(test, 2u).store, POSTING_KEY_STORE_LOCKED);
    look_holds(test, 2u, POSTING_KEY_HELD_NOT_KNOWN);
    CHECK_EQ_I64(test, look_at(test, 2u).seen_utc, 1800000060);
}

static void t_a_post_that_waits_shows_with_the_key_of_its_channel(ctest_t *test) {
    const e2e_post_spec post = {.num = 21u, .channel = KEY_LOOK_CHANNEL, .mode = 1u, .text = "Key look",
                                .due_utc = POSTING_BENCH_START_UTC + 60};
    open_a_channel(test, 0u);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&look_bench, &post), EVSTEP_DONE);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_LIVE).post_waits, 1);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_TEST).post_waits, 0);
}

static void t_the_look_says_which_channel_stays_off(ctest_t *test) {
    open_a_channel(test, 1u);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_LIVE).stays_off, 0);
    CHECK_EQ_I64(test, e2e_set_switch(&look_bench, KEY_LOOK_CHANNEL, 0u), EVSTEP_DONE);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_LIVE).stays_off, 1);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_LIVE).channel_on, 0);
    CHECK_EQ_U64(test, look_at(test, POSTING_KEYS_TELEGRAM_BOT_TEST).stays_off, 0);
}

static void t_the_look_names_the_limit_of_the_setting(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = 5400u};
    open_a_channel(test, 0u);
    CHECK_EQ_U64(test, look_at(test, 1u).late_limit_s, 21600u);
    CHECK_EQ_I64(test, posting_bench_step(&look_bench, EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
    CHECK_EQ_U64(test, look_at(test, 1u).late_limit_s, 5400u);
}

static bool staff_used(uint8_t enabled, uint8_t comes_back) {
    static chan_keys_state keys;
    static chan_sync_book book;
    static posting_content_state content;
    static notices_state notices;
    const posting_key_sources sources = {.keys = &keys, .book = &book, .content = &content, .notices = &notices};
    posting_key_look staff;
    posting_key_look live;
    notices.settings.enabled = enabled;
    notices.comes_back = comes_back;
    if (!posting_key_look_from(&sources, POSTING_KEYS_TELEGRAM_BOT_STAFF, &staff)) return false;
    return posting_key_look_from(&sources, POSTING_KEYS_TELEGRAM_BOT_LIVE, &live) && live.channel_on == 0u && staff.channel_on != 0u;
}

static void t_the_staff_key_is_used_while_staff_messages_are_on(ctest_t *test) {
    CHECK(test, !staff_used(0u, NOTICES_STAYS_OFF));
    CHECK(test, staff_used(1u, NOTICES_STAYS_OFF));
    CHECK(test, staff_used(0u, NOTICES_WAITS_FOR_KEY));
}

CTEST_SUITE("posting_key_look",
            {"the_staff_key_is_used_while_staff_messages_are_on", t_the_staff_key_is_used_while_staff_messages_are_on},
            {"without_a_store_nothing_is_known", t_without_a_store_nothing_is_known},
            {"the_look_follows_the_store", t_the_look_follows_the_store},
            {"the_look_says_which_channel_stays_off", t_the_look_says_which_channel_stays_off},
            {"the_look_names_the_limit_of_the_setting", t_the_look_names_the_limit_of_the_setting},
            {"a_post_that_waits_shows_with_the_key_of_its_channel", t_a_post_that_waits_shows_with_the_key_of_its_channel})
