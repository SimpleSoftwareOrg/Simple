#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"

typedef struct drafting_audit_route_spec {
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    uint8_t flags;
    char lang[2];
    uint8_t reserved_byte;
} drafting_audit_route_spec;

typedef struct drafting_audit_channel_spec {
    uint8_t channel;
    uint8_t mode;
    uint8_t enabled;
    uint8_t lang_count;
    uint8_t name_bytes;
    uint32_t tail_len;
    uint8_t reserved_byte;
} drafting_audit_channel_spec;

static drafting_state drafting_audit_config_state;
static unsigned char drafting_audit_config_payload[128];

static editorial_route_set drafting_audit_route_event(const drafting_audit_route_spec *spec) {
    editorial_route_set event;
    memset(&event, 0, sizeof event);
    event.route_id = spec->route_id;
    event.channel = spec->channel;
    event.brand = spec->brand;
    event.kind_mask = spec->kind_mask;
    event.enabled = spec->enabled;
    event.flags = spec->flags;
    memcpy(event.lang, spec->lang, 2);
    event.reserved[0] = spec->reserved_byte;
    return event;
}

static void drafting_audit_route_drop(ctest_t *test, const drafting_audit_route_spec *spec) {
    editorial_route_set event = drafting_audit_route_event(spec);
    drafting_audit_drop(test, &drafting_audit_config_state, &(const drafting_audit_case){.kind = EDITORIAL_ROUTE_SET, .len = sizeof event, .payload = &event});
}

static void drafting_audit_route_accept(ctest_t *test, const drafting_audit_route_spec *spec) {
    editorial_route_set event = drafting_audit_route_event(spec);
    drafting_audit_accept(test, &drafting_audit_config_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_ROUTE_SET,
                                                      .len = sizeof event,
                                                      .payload = &event});
}

static editorial_channel_set drafting_audit_channel_event(const drafting_audit_channel_spec *spec) {
    editorial_channel_set event;
    memset(&event, 0, sizeof event);
    event.channel = spec->channel;
    event.mode = spec->mode;
    event.enabled = spec->enabled;
    event.lang_count = spec->lang_count;
    event.name_bytes = spec->name_bytes;
    event.reserved[0] = spec->reserved_byte;
    return event;
}

static void drafting_audit_channel_drop(ctest_t *test, const drafting_audit_channel_spec *spec) {
    editorial_channel_set event = drafting_audit_channel_event(spec);
    memset(drafting_audit_config_payload, 0, sizeof drafting_audit_config_payload);
    memcpy(drafting_audit_config_payload, &event, sizeof event);
    if (spec->tail_len > 0) memset(drafting_audit_config_payload + sizeof event, 'n', spec->tail_len);
    drafting_audit_drop(test, &drafting_audit_config_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_CHANNEL_SET,
                                                    .len = (uint32_t)sizeof event + spec->tail_len,
                                                    .payload = drafting_audit_config_payload});
}

static void drafting_audit_channel_accept(ctest_t *test, const drafting_audit_channel_spec *spec) {
    editorial_channel_set event = drafting_audit_channel_event(spec);
    memset(drafting_audit_config_payload, 0, sizeof drafting_audit_config_payload);
    memcpy(drafting_audit_config_payload, &event, sizeof event);
    if (spec->tail_len > 0) memset(drafting_audit_config_payload + sizeof event, 'n', spec->tail_len);
    drafting_audit_accept(test, &drafting_audit_config_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_CHANNEL_SET,
                                                      .len = (uint32_t)sizeof event + spec->tail_len,
                                                      .payload = drafting_audit_config_payload});
}

static const drafting_audit_route_spec drafting_audit_bad_routes[] = {
    {.route_id = 0, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 65, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 0, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 17, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 9, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 16, .enabled = 1, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 2, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .flags = 8, .lang = {'e', 'n'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'E', 'N'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', '1'}},
    {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'},
     .reserved_byte = 1}
};

static const drafting_audit_channel_spec drafting_audit_bad_channels[] = {
    {.channel = 0, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 17, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 0, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 4, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 2, .lang_count = 1, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 0, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 5, .name_bytes = 1, .tail_len = 1},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 0, .tail_len = 0},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 33, .tail_len = 32},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 3, .tail_len = 2},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 3, .tail_len = 4},
    {.channel = 1, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = 1, .tail_len = 1,
     .reserved_byte = 1}
};

static void t_route_set_bad_fields_refused(ctest_t *test) {
    drafting_init(&drafting_audit_config_state);
    for (uint32_t index = 0; index < sizeof drafting_audit_bad_routes / sizeof drafting_audit_bad_routes[0];
         index++) {
        drafting_audit_route_drop(test, &drafting_audit_bad_routes[index]);
    }
    CHECK_EQ_U64(test, drafting_audit_config_state.unapplied,
                 sizeof drafting_audit_bad_routes / sizeof drafting_audit_bad_routes[0]);
    CHECK_EQ_U64(test, drafting_audit_config_state.route_count, 0);
}

static void t_route_set_boundaries_accepted(ctest_t *test) {
    drafting_audit_route_spec first = {.route_id = 1, .channel = 1, .brand = 0, .kind_mask = 0,
                                       .enabled = 0, .flags = 0, .lang = {'e', 'n'}};
    drafting_audit_route_spec second = {.route_id = 64, .channel = 16, .brand = 8, .kind_mask = 15,
                                        .enabled = 1, .flags = 7, .lang = {'z', 'z'}};
    drafting_init(&drafting_audit_config_state);
    drafting_audit_route_accept(test, &first);
    drafting_audit_route_accept(test, &second);
    CHECK_EQ_U64(test, drafting_audit_config_state.route_count, 2);
    CHECK_EQ_U64(test, drafting_audit_config_state.routes[0].route_id, 1);
    CHECK_EQ_U64(test, drafting_audit_config_state.routes[63].route_id, 64);
    CHECK_EQ_U64(test, drafting_audit_config_state.routes[63].channel, 16);
}

static void t_route_capacity_64_at_value_and_one_past(ctest_t *test) {
    drafting_audit_route_spec spec = {.channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = {'e', 'n'}};
    drafting_init(&drafting_audit_config_state);
    for (uint32_t number = 1; number <= 64; number++) {
        spec.route_id = (uint16_t)number;
        editorial_route_set event = drafting_audit_route_event(&spec);
        CHECK(test, drafting_audit_fold_raw(&drafting_audit_config_state, EDITORIAL_ROUTE_SET, sizeof event, &event));
    }
    CHECK_EQ_U64(test, drafting_audit_config_state.route_count, 64);
    CHECK_EQ_U64(test, drafting_audit_config_state.unapplied, 0);
    spec.route_id = 65;
    drafting_audit_route_drop(test, &spec);
    CHECK_EQ_U64(test, drafting_audit_config_state.route_count, 64);
}

static void t_channel_set_bad_fields_refused(ctest_t *test) {
    drafting_init(&drafting_audit_config_state);
    for (uint32_t index = 0; index < sizeof drafting_audit_bad_channels / sizeof drafting_audit_bad_channels[0];
         index++) {
        drafting_audit_channel_drop(test, &drafting_audit_bad_channels[index]);
    }
    CHECK_EQ_U64(test, drafting_audit_config_state.unapplied,
                 sizeof drafting_audit_bad_channels / sizeof drafting_audit_bad_channels[0]);
    for (uint32_t index = 0; index < DRAFTING_CHANNELS_CAP; index++) {
        CHECK_EQ_U64(test, drafting_audit_config_state.channels[index].used, 0);
    }
}

static void t_channel_set_boundaries_accepted(ctest_t *test) {
    drafting_audit_channel_spec first = {.channel = 1, .mode = 1, .enabled = 0, .lang_count = 1,
                                         .name_bytes = 1, .tail_len = 1};
    drafting_audit_channel_spec second = {.channel = 16, .mode = 3, .enabled = 1, .lang_count = 4,
                                          .name_bytes = 32, .tail_len = 32};
    drafting_init(&drafting_audit_config_state);
    drafting_audit_channel_accept(test, &first);
    drafting_audit_channel_accept(test, &second);
    CHECK_EQ_U64(test, drafting_audit_config_state.channels[0].used, 1);
    CHECK_EQ_U64(test, drafting_audit_config_state.channels[15].used, 1);
    CHECK_EQ_U64(test, drafting_audit_config_state.channels[15].name_bytes, 32);
    CHECK_EQ_U64(test, drafting_audit_config_state.channels[15].enabled, 1);
}

static void t_channel_capacity_16_at_value_and_one_past(ctest_t *test) {
    drafting_audit_channel_spec spec = {.mode = 1, .enabled = 1, .lang_count = 1,
                                        .name_bytes = 1, .tail_len = 1};
    drafting_init(&drafting_audit_config_state);
    for (uint32_t number = 1; number <= 16; number++) {
        editorial_channel_set event;
        spec.channel = (uint8_t)number;
        event = drafting_audit_channel_event(&spec);
        memcpy(drafting_audit_config_payload, &event, sizeof event);
        drafting_audit_config_payload[sizeof event] = 'n';
        CHECK(test, drafting_audit_fold_raw(&drafting_audit_config_state, EDITORIAL_CHANNEL_SET,
                                            (uint32_t)(sizeof event + 1), drafting_audit_config_payload));
    }
    CHECK_EQ_U64(test, drafting_audit_config_state.unapplied, 0);
    spec.channel = 17;
    drafting_audit_channel_drop(test, &spec);
}

static void t_planning_window_bounds_accepted(ctest_t *test) {
    editorial_planning_window_set event = {.days_before = 1};
    drafting_init(&drafting_audit_config_state);
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_config_state), 30);
    drafting_audit_accept(test, &drafting_audit_config_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_config_state), 1);
    event.days_before = 365;
    drafting_audit_accept(test, &drafting_audit_config_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_config_state), 365);
}

static void t_planning_window_bounds_refused(ctest_t *test) {
    editorial_planning_window_set event = {.days_before = 0};
    drafting_init(&drafting_audit_config_state);
    drafting_audit_drop(test, &drafting_audit_config_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.days_before = 366;
    drafting_audit_drop(test, &drafting_audit_config_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_config_state), 30);
    event.days_before = 30;
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_config_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                    .len = sizeof event,
                                                    .payload = &event});
}

static void t_planning_window_wrong_length_unhandled(ctest_t *test) {
    unsigned char bytes[8] = {0};
    drafting_init(&drafting_audit_config_state);
    drafting_audit_unhandled(test, &drafting_audit_config_state,
                             &(const drafting_audit_case){.kind = EDITORIAL_PLANNING_WINDOW_SET,
                                                         .len = 7,
                                                         .payload = bytes});
}

CTEST_SUITE("drafting_audit_stored_config",
            {"route_set_bad_fields_refused", t_route_set_bad_fields_refused},
            {"route_set_boundaries_accepted", t_route_set_boundaries_accepted},
            {"route_capacity_64_at_value_and_one_past", t_route_capacity_64_at_value_and_one_past},
            {"channel_set_bad_fields_refused", t_channel_set_bad_fields_refused},
            {"channel_set_boundaries_accepted", t_channel_set_boundaries_accepted},
            {"channel_capacity_16_at_value_and_one_past", t_channel_capacity_16_at_value_and_one_past},
            {"planning_window_bounds_accepted", t_planning_window_bounds_accepted},
            {"planning_window_bounds_refused", t_planning_window_bounds_refused},
            {"planning_window_wrong_length_unhandled", t_planning_window_wrong_length_unhandled})
