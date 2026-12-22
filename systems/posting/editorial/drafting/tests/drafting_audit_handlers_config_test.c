#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

typedef struct drafting_audit_handler_route_spec {
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    uint8_t flags;
    char lang[2];
} drafting_audit_handler_route_spec;

typedef struct drafting_audit_handler_channel_spec {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t lang_count;
    uint8_t name_bytes;
    uint32_t tail_len;
} drafting_audit_handler_channel_spec;

static unsigned char drafting_audit_handler_config_payload[128];

static editorial_route_set drafting_audit_handler_route(const drafting_audit_handler_route_spec *spec) {
    editorial_route_set event;
    memset(&event, 0, sizeof event);
    event.route_id = spec->route_id;
    event.channel = spec->channel;
    event.brand = spec->brand;
    event.kind_mask = spec->kind_mask;
    event.enabled = spec->enabled;
    event.flags = spec->flags;
    memcpy(event.lang, spec->lang, 2);
    return event;
}

static editorial_channel_set drafting_audit_handler_channel(const drafting_audit_handler_channel_spec *spec) {
    editorial_channel_set event;
    memset(&event, 0, sizeof event);
    event.channel = spec->channel;
    event.mode = spec->mode;
    event.enabled = spec->enabled;
    event.lang_count = spec->lang_count;
    event.name_bytes = spec->name_bytes;
    return event;
}

static const drafting_audit_handler_route_spec drafting_audit_handler_bad_routes[] = {
    {.route_id = 0, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 65, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 0, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 17, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 9, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 16, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 2, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .flags = 8, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'E', 'n'}}
};

static const drafting_audit_handler_channel_spec drafting_audit_handler_bad_channels[] = {
    {.channel = 0, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 17, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 0, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 4, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 2, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 0, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 5, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 0, .tail_len = 0}
};

static void t_handler_route_set_refusals(ctest_t *test) {
    drafting_audit_bench_open(test);
    for (uint32_t index = 0; index < sizeof drafting_audit_handler_bad_routes /
                                        sizeof drafting_audit_handler_bad_routes[0]; index++) {
        editorial_route_set event = drafting_audit_handler_route(&drafting_audit_handler_bad_routes[index]);
        drafting_audit_expect_bench_dropped(test, EDITORIAL_ROUTE_SET, &event, sizeof event);
    }
    CHECK_EQ_U64(test, drafting_bench_state()->route_count, 0);
}

static void t_handler_route_set_padding_and_length_refusals(ctest_t *test) {
    drafting_audit_handler_route_spec spec = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                              .enabled = 1, .lang = {'e', 'n'}};
    editorial_route_set event = drafting_audit_handler_route(&spec);
    drafting_audit_bench_open(test);
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_ROUTE_SET, &event, sizeof event);
    event = drafting_audit_handler_route(&spec);
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_ROUTE_SET, &event, sizeof event - 1u);
}

static void t_handler_channel_set_refusals(ctest_t *test) {
    drafting_audit_bench_open(test);
    for (uint32_t index = 0; index < sizeof drafting_audit_handler_bad_channels /
                                        sizeof drafting_audit_handler_bad_channels[0]; index++) {
        editorial_channel_set event = drafting_audit_handler_channel(&drafting_audit_handler_bad_channels[index]);
        uint32_t tail_len = drafting_audit_handler_bad_channels[index].tail_len;
        memset(drafting_audit_handler_config_payload, 0, 128);
        memcpy(drafting_audit_handler_config_payload, &event, sizeof event);
        if (tail_len > 0) memset(drafting_audit_handler_config_payload + sizeof event, 'c', tail_len);
        drafting_audit_expect_bench_dropped(test, EDITORIAL_CHANNEL_SET, drafting_audit_handler_config_payload,
                                            (uint32_t)sizeof event + tail_len);
    }
}

static void t_handler_channel_set_padding_and_tail_refusals(ctest_t *test) {
    drafting_audit_handler_channel_spec spec = {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1,
                                                .name_bytes = 3, .tail_len = 2};
    editorial_channel_set event = drafting_audit_handler_channel(&spec);
    drafting_audit_bench_open(test);
    memset(drafting_audit_handler_config_payload, 0, 128);
    memcpy(drafting_audit_handler_config_payload, &event, sizeof event);
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_CHANNEL_SET,
                                               drafting_audit_handler_config_payload,
                                               (uint32_t)(sizeof event + 2));
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_CHANNEL_SET,
                                               drafting_audit_handler_config_payload,
                                               (uint32_t)(sizeof event + 4));
    spec.name_bytes = 33;
    spec.tail_len = 33;
    event = drafting_audit_handler_channel(&spec);
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_CHANNEL_SET, &event, sizeof event);
    event = drafting_audit_handler_channel(&spec);
    event.name_bytes = 1;
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_CHANNEL_SET, &event, sizeof event);
}

static void t_handler_planning_window_refusals(ctest_t *test) {
    editorial_planning_window_set event = {.days_before = 0};
    drafting_audit_bench_open(test);
    drafting_audit_expect_bench_dropped(test, EDITORIAL_PLANNING_WINDOW_SET, &event, sizeof event);
    event.days_before = 366;
    drafting_audit_expect_bench_dropped(test, EDITORIAL_PLANNING_WINDOW_SET, &event, sizeof event);
    event.days_before = 30;
    event.reserved[0] = 1;
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_PLANNING_WINDOW_SET, &event, sizeof event);
    event.reserved[0] = 0;
    drafting_audit_expect_bench_layout_refused(test, EDITORIAL_PLANNING_WINDOW_SET, &event, sizeof event - 1u);
}

CTEST_SUITE("drafting_audit_handlers_config",
            {"handler_route_set_refusals", t_handler_route_set_refusals},
            {"handler_route_set_padding_and_length_refusals",
             t_handler_route_set_padding_and_length_refusals},
            {"handler_channel_set_refusals", t_handler_channel_set_refusals},
            {"handler_channel_set_padding_and_tail_refusals",
             t_handler_channel_set_padding_and_tail_refusals},
            {"handler_planning_window_refusals", t_handler_planning_window_refusals})
