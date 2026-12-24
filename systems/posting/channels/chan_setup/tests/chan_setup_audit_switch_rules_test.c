#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_rules_bench;
static chan_setup_audit_snapshot chan_setup_audit_rules_before;

static void chan_setup_audit_rules_seed_ready(ctest_t *test, uint8_t channel, bool with_route, bool with_ids) {
    chan_setup_audit_open(test, &chan_setup_audit_rules_bench);
    chan_setup_bench_seed_ready_channel(channel, 1u, with_route, with_ids);
}

static void chan_setup_audit_rules_expect_switch_event(ctest_t *test, uint8_t channel, uint8_t enabled) {
    ev_head head;
    const unsigned char *payload = NULL;
    channels_switch_set event = {0};
    CHECK(test, chan_setup_bench_first(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.len, sizeof event);
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.person, 1u);
    CHECK_EQ_U64(test, event.channel, channel);
    CHECK_EQ_U64(test, event.enabled, enabled);
}

static void t_chan_setup_audit_switch_on_no_descriptor_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    chan_setup_bench_content()->channels[0].has_desc = 0u;
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 7u);
}

static void t_chan_setup_audit_switch_on_modes_2_and_3_refused(ctest_t *test) {
    static const uint8_t modes[] = {2u, 3u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_rules_bench);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    for (index = 0u; index < sizeof modes / sizeof modes[0]; index++) {
        posting_content_channel *slot = &chan_setup_bench_content()->channels[0];
        slot->mode = modes[index];
        slot->desc.mode = modes[index];
        chan_setup_audit_mark(&chan_setup_audit_rules_before);
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
            "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 8u);
    }
}

static void t_chan_setup_audit_switch_on_services_0_and_9_refused(ctest_t *test) {
    static const uint8_t services[] = {0u, 9u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_rules_bench);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    for (index = 0u; index < sizeof services / sizeof services[0]; index++) {
        chan_setup_bench_content()->channels[0].desc.service = services[index];
        chan_setup_audit_mark(&chan_setup_audit_rules_before);
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
            "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
        chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 8u);
    }
}

static void t_chan_setup_audit_switch_on_services_1_and_8_allowed(ctest_t *test) {
    static const uint8_t services[] = {1u, 8u};
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_rules_bench);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    for (index = 0u; index < sizeof services / sizeof services[0]; index++) {
        chan_setup_bench_content()->channels[0].desc.service = services[index];
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
            "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
        chan_setup_audit_expect_allowed(test, &chan_setup_audit_rules_bench, 2u);
        CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET), 1u);
    }
}

static void t_chan_setup_audit_switch_on_channel_disabled_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    chan_setup_bench_content()->channels[0].enabled = 0u;
    chan_setup_bench_content()->channels[0].desc.enabled = 0u;
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 9u);
}

static void t_chan_setup_audit_switch_on_no_route_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, false, true);
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 10u);
}

static void t_chan_setup_audit_switch_on_disabled_route_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    chan_setup_bench_content()->places.routes[0].enabled = 0u;
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 10u);
}

static void t_chan_setup_audit_switch_on_no_ids_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, false);
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 11u);
}

static void t_chan_setup_audit_switch_on_channel_ids_only_allowed(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, false);
    chan_setup_bench_content()->places.channel_route_ids[0] = chan_setup_bench_place(1u);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_rules_bench, 2u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET), 1u);
}

static void t_chan_setup_audit_switch_on_route_ids_only_allowed(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, false);
    chan_setup_bench_content()->places.route_slot_ids[0] = chan_setup_bench_place(1u);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_rules_bench, 2u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET), 1u);
}

static void t_chan_setup_audit_switch_on_ids_nobody_uses_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, false);
    chan_setup_bench_content()->places.route_slot_ids[0] = chan_setup_bench_place(1u);
    chan_setup_bench_content()->places.routes[0].kind_mask = 0u;
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 11u);
    CHECK(test, strstr(chan_setup_audit_rules_bench.reply_text, "route_ids_set, route_id 0") != NULL);
}

static void t_chan_setup_audit_switch_on_old_publisher_stopped_false_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":false}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 12u);
}

static void t_chan_setup_audit_switch_on_old_publisher_stopped_missing_refused(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    chan_setup_audit_mark(&chan_setup_audit_rules_before);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true}"), EVTEST_OK);
    chan_setup_audit_expect_refusal(test, &chan_setup_audit_rules_bench, &chan_setup_audit_rules_before, 12u);
}

static void t_chan_setup_audit_switch_on_all_prerequisites_allowed(ctest_t *test) {
    chan_setup_audit_rules_seed_ready(test, 1u, true, true);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u,
        "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_rules_bench, 2u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET), 1u);
    chan_setup_audit_rules_expect_switch_event(test, 1u, 1u);
}

static void t_chan_setup_audit_switch_off_without_prerequisites_allowed(ctest_t *test) {
    static const uint8_t channels[] = {1u, 16u};
    static const char *const cases[] = {
        "{\"channel\":1,\"enabled\":false}", "{\"channel\":16,\"enabled\":false}"
    };
    size_t index;
    chan_setup_audit_open(test, &chan_setup_audit_rules_bench);
    for (index = 0u; index < sizeof channels / sizeof channels[0]; index++) {
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_rules_bench, 1u, cases[index]),
                     EVTEST_OK);
        chan_setup_audit_expect_allowed(test, &chan_setup_audit_rules_bench, 2u);
        CHECK_EQ_U64(test, chan_setup_bench_count(&chan_setup_audit_rules_bench, CHANNELS_SWITCH_SET), 1u);
        chan_setup_audit_rules_expect_switch_event(test, channels[index], 0u);
    }
}

CTEST_SUITE("chan_setup_audit_switch_rules",
            {"switch_on_no_descriptor_refused", t_chan_setup_audit_switch_on_no_descriptor_refused},
            {"switch_on_modes_2_and_3_refused", t_chan_setup_audit_switch_on_modes_2_and_3_refused},
            {"switch_on_services_0_and_9_refused", t_chan_setup_audit_switch_on_services_0_and_9_refused},
            {"switch_on_services_1_and_8_allowed", t_chan_setup_audit_switch_on_services_1_and_8_allowed},
            {"switch_on_channel_disabled_refused", t_chan_setup_audit_switch_on_channel_disabled_refused},
            {"switch_on_no_route_refused", t_chan_setup_audit_switch_on_no_route_refused},
            {"switch_on_disabled_route_refused", t_chan_setup_audit_switch_on_disabled_route_refused},
            {"switch_on_no_ids_refused", t_chan_setup_audit_switch_on_no_ids_refused},
            {"switch_on_channel_ids_only_allowed", t_chan_setup_audit_switch_on_channel_ids_only_allowed},
            {"switch_on_ids_nobody_uses_refused", t_chan_setup_audit_switch_on_ids_nobody_uses_refused},
            {"switch_on_route_ids_only_allowed", t_chan_setup_audit_switch_on_route_ids_only_allowed},
            {"switch_on_old_publisher_stopped_false_refused",
             t_chan_setup_audit_switch_on_old_publisher_stopped_false_refused},
            {"switch_on_old_publisher_stopped_missing_refused",
             t_chan_setup_audit_switch_on_old_publisher_stopped_missing_refused},
            {"switch_on_all_prerequisites_allowed", t_chan_setup_audit_switch_on_all_prerequisites_allowed},
            {"switch_off_without_prerequisites_allowed",
             t_chan_setup_audit_switch_off_without_prerequisites_allowed})
