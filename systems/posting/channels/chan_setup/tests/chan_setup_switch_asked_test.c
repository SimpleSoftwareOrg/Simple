#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

enum { ASKED_SWITCH = 1 };

static const char asked_on[] = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}";
static const char asked_coded[] = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,"
                                  "\"leaves\":\"0123456789abcdef\",\"from\":17}";
static chan_setup_bench asked_bench;

static void asked_open(ctest_t *test) {
    chan_setup_audit_open(test, &asked_bench);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    asked_bench.nobody_agrees = 1u;
}

static channels_switch_asked asked_call(ctest_t *test, const char *args) {
    channels_switch_asked asked = {0};
    const unsigned char *payload = NULL;
    ev_head head;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&asked_bench, ASKED_SWITCH, args), EVTEST_OK);
    CHECK(test, chan_setup_bench_first(&asked_bench, CHANNELS_SWITCH_ASKED, &head, &payload));
    if (payload != NULL) memcpy(&asked, payload, sizeof asked);
    return asked;
}

static void t_a_call_alone_switches_nothing_on(ctest_t *test) {
    channels_switch_asked asked;
    asked_open(test);
    asked = asked_call(test, asked_on);
    CHECK_EQ_U64(test, evtest_output_count(&asked_bench.kit.bench), 1u);
    CHECK_EQ_U64(test, asked.conn, 11u);
    CHECK_EQ_U64(test, asked.person, 1u);
    CHECK_EQ_U64(test, asked.channel, 1u);
    CHECK_EQ_U64(test, asked.from, 1u);
    CHECK_EQ_U64(test, asked.has_code, 0u);
}

static void t_code_and_line_are_carried(ctest_t *test) {
    channels_switch_asked asked;
    asked_open(test);
    asked = asked_call(test, asked_coded);
    CHECK_EQ_U64(test, asked.has_code, 1u);
    CHECK_EQ_U64(test, asked.from, 17u);
    CHECK_EQ_I64(test, memcmp(asked.code, "0123456789abcdef", sizeof asked.code), 0);
}

static void t_a_code_of_another_length_is_no_code(ctest_t *test) {
    static const uint8_t none[CHANNELS_SWITCH_CODE_BYTES] = {0};
    channels_switch_asked asked;
    asked_open(test);
    asked = asked_call(test, "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"leaves\":\"0123\"}");
    CHECK_EQ_U64(test, asked.has_code, 1u);
    CHECK_EQ_I64(test, memcmp(asked.code, none, sizeof none), 0);
}

static void t_wrong_code_and_line_are_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"leaves\":7}",
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"from\":0}",
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"from\":\"2\"}"};
    asked_open(test);
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&asked_bench, ASKED_SWITCH, cases[index]), EVTEST_OK);
        CHECK_EQ_U64(test, asked_bench.reply_error, 1u);
        CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_ASKED), 0u);
        CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_SET), 0u);
    }
}

static void asked_expect_agreed_is_refused(ctest_t *test, const channels_switch_asked *asked) {
    CHECK_EQ_I64(test, chan_setup_bench_agree(&asked_bench, asked), EVTEST_OK);
    CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_SET), 0u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_CALL_REPLY), 1u);
    chan_setup_audit_expect_code(test, &asked_bench, 2u, asked->channel == 1u ? 9u : 7u);
}

static void t_agreed_looks_at_the_channel_again(ctest_t *test) {
    channels_switch_asked asked;
    asked_open(test);
    asked = asked_call(test, asked_on);
    chan_setup_bench_content()->channels[0].enabled = 0u;
    chan_setup_bench_content()->channels[0].desc.enabled = 0u;
    asked_expect_agreed_is_refused(test, &asked);
    asked.channel = 2u;
    asked_expect_agreed_is_refused(test, &asked);
}

static void t_agreed_looks_at_the_right_again(ctest_t *test) {
    channels_switch_asked asked;
    asked_open(test);
    asked = asked_call(test, asked_on);
    CHECK_EQ_I64(test, chan_setup_bench_remove_person(&asked_bench, 1u, 200), EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_agree(&asked_bench, &asked), EVTEST_OK);
    CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_SET), 0u);
    chan_setup_audit_expect_code(test, &asked_bench, 2u, 2u);
}

static void t_agreed_switches_on_for_the_person_who_asked(ctest_t *test) {
    channels_switch_asked asked;
    channels_switch_set set = {0};
    const unsigned char *payload = NULL;
    ev_head head;
    asked_open(test);
    asked = asked_call(test, asked_on);
    CHECK_EQ_I64(test, chan_setup_bench_agree(&asked_bench, &asked), EVTEST_OK);
    CHECK(test, chan_setup_bench_first(&asked_bench, CHANNELS_SWITCH_SET, &head, &payload));
    if (payload != NULL) memcpy(&set, payload, sizeof set);
    CHECK_EQ_U64(test, set.person, 1u);
    CHECK_EQ_U64(test, set.channel, 1u);
    CHECK_EQ_U64(test, set.enabled, 1u);
    chan_setup_audit_expect_code(test, &asked_bench, 1u, 0u);
}

static uint32_t asked_step_named(ctest_t *test, uint16_t kind, const void *fixed, uint32_t bytes) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + 1];
    const chan_setup_bench_ev spec = {.kind = kind, .len = bytes + 1u, .payload = room, .time_us = 300};
    memcpy(room, fixed, bytes);
    room[bytes] = 'a';
    CHECK_EQ_I64(test, chan_setup_bench_step(&asked_bench, &spec), EVTEST_OK);
    return chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_SET);
}

static uint32_t asked_after_service(ctest_t *test, uint8_t mode, uint8_t enabled, uint8_t service) {
    const editorial_channel_set set = {.channel = 1u, .mode = mode, .enabled = enabled, .lang_count = 1u, .name_bytes = 1u};
    const editorial_channel_desc desc = {.channel = 1u, .mode = mode, .enabled = enabled, .service = service, .lang_count = 1u,
                                         .name_bytes = 1u, .outcome_class = EDITORIAL_CLASS_MANUAL, .image_rule = EDITORIAL_IMAGE_NONE};
    const uint32_t count = asked_step_named(test, EDITORIAL_CHANNEL_SET, &set, sizeof set);
    return count + asked_step_named(test, EDITORIAL_CHANNEL_DESC, &desc, sizeof desc);
}

static uint32_t asked_after_settings(ctest_t *test, uint8_t mode, uint8_t enabled) {
    return asked_after_service(test, mode, enabled, 1u);
}

static void t_a_channel_that_was_shut_with_its_switch_on_is_switched_off(ctest_t *test) {
    chan_sync_channel *channel;
    asked_open(test);
    channel = &chan_setup_bench_sync()->channels[0];
    *channel = (chan_sync_channel){.channel = 1u, .has_desc = 1u, .mode = EDITORIAL_MODE_API, .service = 1u};
    CHECK_EQ_U64(test, asked_after_settings(test, EDITORIAL_MODE_API, 1u), 2u);
    chan_setup_bench_content()->last_look.channels[0].is_switched_off = 1u;
    CHECK_EQ_U64(test, asked_after_settings(test, EDITORIAL_MODE_API, 1u), 0u);
}

static void t_another_service_switches_the_channel_off(ctest_t *test) {
    asked_open(test);
    chan_setup_bench_sync()->channels[0].service = 1u;
    chan_setup_bench_sync()->channels[0].switch_on = 1u;
    CHECK_EQ_U64(test, asked_after_service(test, EDITORIAL_MODE_API, 1u, 1u), 0u);
    CHECK_EQ_U64(test, asked_after_service(test, EDITORIAL_MODE_API, 1u, 2u), 1u);
}

static void t_what_the_sender_holds_as_disabled_is_not_switched_on(ctest_t *test) {
    chan_sync_channel *channel;
    asked_open(test);
    channel = &chan_setup_bench_sync()->channels[0];
    *channel = (chan_sync_channel){.channel = 1u, .has_desc = 1u, .mode = EDITORIAL_MODE_API, .service = 1u};
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&asked_bench, ASKED_SWITCH, asked_on), EVTEST_OK);
    CHECK_EQ_U64(test, chan_setup_bench_count(&asked_bench, CHANNELS_SWITCH_ASKED), 0u);
    chan_setup_audit_expect_code(test, &asked_bench, 2u, 9u);
}

static void t_a_channel_that_is_disabled_is_switched_off_too(ctest_t *test) {
    asked_open(test);
    CHECK_EQ_U64(test, asked_after_settings(test, EDITORIAL_MODE_API, 0u), 0u);
    chan_setup_bench_sync()->channels[0].switch_on = 1u;
    CHECK_EQ_U64(test, asked_after_settings(test, EDITORIAL_MODE_API, 1u), 0u);
    CHECK_EQ_U64(test, asked_after_settings(test, EDITORIAL_MODE_API, 0u), 2u);
    CHECK_EQ_U64(test, asked_after_settings(test, 2u, 1u), 2u);
}

CTEST_SUITE("chan_setup_switch_asked",
            {"a_call_alone_switches_nothing_on", t_a_call_alone_switches_nothing_on},
            {"code_and_line_are_carried", t_code_and_line_are_carried},
            {"a_code_of_another_length_is_no_code", t_a_code_of_another_length_is_no_code},
            {"wrong_code_and_line_are_refused", t_wrong_code_and_line_are_refused},
            {"agreed_looks_at_the_channel_again", t_agreed_looks_at_the_channel_again},
            {"agreed_looks_at_the_right_again", t_agreed_looks_at_the_right_again},
            {"agreed_switches_on_for_the_person_who_asked", t_agreed_switches_on_for_the_person_who_asked},
            {"a_channel_that_was_shut_with_its_switch_on_is_switched_off", t_a_channel_that_was_shut_with_its_switch_on_is_switched_off},
            {"another_service_switches_the_channel_off", t_another_service_switches_the_channel_off},
            {"what_the_sender_holds_as_disabled_is_not_switched_on", t_what_the_sender_holds_as_disabled_is_not_switched_on},
            {"a_channel_that_is_disabled_is_switched_off_too", t_a_channel_that_is_disabled_is_switched_off_too})
