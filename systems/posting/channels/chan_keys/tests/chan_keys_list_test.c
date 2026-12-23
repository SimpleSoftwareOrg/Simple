#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"

static const char *const LIST_NOT_SET =
    "Posting keys. Values are never shown.\n"
    "1 Telegram, Bot token, test: not set.\n"
    "2 Telegram, Bot token, live: not set.\n"
    "3 Telegram, Bot token, staff group only: not set.\n"
    "Not set can also mean that the key stands only in the server's credentials file.\n"
    "For now keys are entered on the server itself. There is no page and no link for it.\n"
    "Never write a key in the chat. A key written in the chat is not used and must be replaced at the provider.\n";

static chan_keys_bench list_bench;

static void chan_keys_list_after(ctest_t *test, uint8_t action, uint32_t change) {
    channels_key_changed event = chan_keys_bench_change(1u, action, change);
    CHECK_EQ_I64(test, chan_keys_bench_push(&list_bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&list_bench, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, list_bench.replies, 1);
    CHECK_EQ_U64(test, list_bench.is_error, 0);
}

static void chan_keys_list_open(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&list_bench));
    chan_keys_bench_seed_people();
}

static void t_chan_keys_list_says_not_set_and_no_page(ctest_t *test) {
    chan_keys_list_open(test);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&list_bench, "{}"), EVTEST_OK);
    CHECK_EQ_STR(test, list_bench.reply, LIST_NOT_SET);
}

static void t_chan_keys_list_says_who_set_a_key_and_when(ctest_t *test) {
    chan_keys_list_open(test);
    chan_keys_list_after(test, CHANNELS_KEY_SET, 1u);
    CHECK(test, chan_keys_bench_says(&list_bench,
        "1 Telegram, Bot token, test: set by person 1 on 2027-01-15 08:01 UTC; fingerprint 1a2b 3c4d; "
        "previous value kept: no.\n2 Telegram, Bot token, live: not set.\n"));
    chan_keys_list_after(test, CHANNELS_KEY_BACK, 2u);
    CHECK(test, chan_keys_bench_says(&list_bench,
        "test: set, previous value brought back by person 1 on 2027-01-15 08:02 UTC; fingerprint 1a2b 3c4d; "
        "previous value kept: yes.\n"));
    chan_keys_list_after(test, CHANNELS_KEY_RENEWED, 3u);
    CHECK(test, chan_keys_bench_says(&list_bench, "test: set, renewed by the server on 2027-01-15 08:03 UTC;"));
    chan_keys_list_after(test, CHANNELS_KEY_FOUND_AT_START, 4u);
    CHECK(test, chan_keys_bench_says(&list_bench, "test: set by person 1 on 2027-01-15 08:04 UTC;"));
}

static void t_chan_keys_list_says_removed_without_a_fingerprint(ctest_t *test) {
    chan_keys_list_open(test);
    chan_keys_list_after(test, CHANNELS_KEY_REMOVED, 2u);
    CHECK(test, chan_keys_bench_says(&list_bench, "test: removed by person 1 on 2027-01-15 08:02 UTC.\n"));
    CHECK(test, !chan_keys_bench_says(&list_bench, "fingerprint"));
}

static void t_chan_keys_list_says_removed_for_a_removal_found_at_start(ctest_t *test) {
    channels_key_changed event = chan_keys_bench_change(1u, CHANNELS_KEY_REMOVED, 6u);
    chan_keys_list_open(test);
    chan_keys_list_after(test, CHANNELS_KEY_SET, 5u);
    event.action = CHANNELS_KEY_FOUND_AT_START;
    CHECK_EQ_I64(test, chan_keys_bench_push(&list_bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&list_bench, "{}"), EVTEST_OK);
    CHECK(test, chan_keys_bench_says(&list_bench, "test: removed by person 1 on 2027-01-15 08:06 UTC.\n"));
}

static void t_chan_keys_list_says_plainly_that_a_key_is_missing(ctest_t *test) {
    chan_keys_list_open(test);
    chan_keys_list_after(test, CHANNELS_KEY_SET, 1u);
    chan_keys_list_after(test, CHANNELS_KEY_MISSING_AT_START, 30u);
    CHECK(test, chan_keys_bench_says(&list_bench,
        "1 Telegram, Bot token, test: missing on this server: it was set by person 1 on 2027-01-15 08:01 UTC and is no "
        "longer there since the start of 2027-01-15 08:30 UTC. The key store may have been lost or damaged. "
        "Enter the key again.\n"));
}

static void t_chan_keys_list_gives_the_page_and_the_rule_for_it(ctest_t *test) {
    chan_keys_list_open(test);
    CHECK_EQ_I64(test, chan_keys_bench_page(&list_bench, "https://keys.club.example/keys"), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&list_bench, "{}"), EVTEST_OK);
    CHECK(test, chan_keys_bench_says(&list_bench,
        "Page to enter keys: https://keys.club.example/keys\nOpen this address only.\nNever write a key in the chat."));
    CHECK(test, !chan_keys_bench_says(&list_bench, "no link"));
}

static void t_chan_keys_list_writes_a_time_beyond_the_calendar_as_unknown(ctest_t *test) {
    channels_key_changed event = chan_keys_bench_change(1u, CHANNELS_KEY_SET, 1u);
    chan_keys_list_open(test);
    event.at_utc = INT64_MAX;
    CHECK_EQ_I64(test, chan_keys_bench_push(&list_bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&list_bench, "{}"), EVTEST_OK);
    CHECK(test, chan_keys_bench_says(&list_bench, "test: set by person 1 on an unknown time;"));
}

CTEST_SUITE("chan_keys_list",
            {"says_not_set_and_no_page", t_chan_keys_list_says_not_set_and_no_page},
            {"says_who_set_a_key_and_when", t_chan_keys_list_says_who_set_a_key_and_when},
            {"says_removed_without_a_fingerprint", t_chan_keys_list_says_removed_without_a_fingerprint},
            {"says_removed_for_a_removal_found_at_start", t_chan_keys_list_says_removed_for_a_removal_found_at_start},
            {"says_plainly_that_a_key_is_missing", t_chan_keys_list_says_plainly_that_a_key_is_missing},
            {"gives_the_page_and_the_rule_for_it", t_chan_keys_list_gives_the_page_and_the_rule_for_it},
            {"writes_a_time_beyond_the_calendar_as_unknown",
             t_chan_keys_list_writes_a_time_beyond_the_calendar_as_unknown})
