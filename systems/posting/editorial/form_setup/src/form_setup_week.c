#include <string.h>

#include "systems/posting/editorial/form_setup/src/form_setup_internal.h"

static const char *const WEEK_RULE_KEYS[2] = {"kind", "channel"};
static const char *const WEEK_STORY_KEYS[4] = {"kind", "route_id", "channel", "story"};

static uint8_t form_setup_week_byte(uint64_t raw) {
    uint8_t narrowed = 0u;
    memcpy(&narrowed, &raw, sizeof narrowed);
    return narrowed;
}

static bool form_setup_week_parse_channel(form_setup_run *run, uint8_t *out_channel) {
    args_keys keys = {.names = WEEK_RULE_KEYS, .count = sizeof WEEK_RULE_KEYS / sizeof WEEK_RULE_KEYS[0]};
    args_field channel_field = {"channel", "Refused: channel is required (1..16).\n",
                                "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1,
                                EDITORIAL_CHANNELS_MAX};
    uint64_t raw_channel = 0u;
    args_known(&run->args, &keys);
    if (args_failing(&run->args)) return false;
    if (args_u64(&run->args, &channel_field, &raw_channel) != ARGS_GIVEN) return false;
    if (args_failing(&run->args)) return false;
    if (raw_channel < 1u || raw_channel > EDITORIAL_CHANNELS_MAX) return false;
    *out_channel = form_setup_week_byte(raw_channel);
    return true;
}

static bool form_setup_week_emit(ev_out *out, uint8_t channel, uint8_t enabled) {
    editorial_rule_week_batch event;
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.enabled = enabled;
    return form_setup_emit_rule_set(out, &event);
}

static bool form_setup_week_allowed(const form_setup_run *run, uint8_t channel, uint8_t enabled) {
    if (enabled == 1u && rules_week_batch_enabled(run->rules, channel)) {
        form_setup_refuse(run, FORM_SETUP_REASON_DUPLICATE, "Refused: week batch rule is already on.\n");
        return false;
    }
    if (enabled == 0u && !rules_week_batch_enabled(run->rules, channel)) {
        form_setup_missing(run, "Not found: week batch rule is not set.\n");
        return false;
    }
    if (enabled == 1u && (run->rules->zone_set != 1u || !rules_zone_valid(&run->rules->zone))) {
        form_setup_refuse(run, FORM_SETUP_REASON_NO_ZONE,
                          "Refused: set timezone rule before enabling week batch.\n");
        return false;
    }
    return true;
}

static void form_setup_week_apply(form_setup_run *run, uint8_t enabled) {
    uint8_t channel = 0u;
    if (!form_setup_week_parse_channel(run, &channel)) {
        form_setup_refuse(run, FORM_SETUP_REASON_OUT_OF_RANGE,
                          "Refused: week_batch_add or week_batch_remove needs channel 1..16.\n");
        return;
    }
    if (!form_setup_week_allowed(run, channel, enabled)) return;
    if (!form_setup_week_emit(run->out, channel, enabled)) return;
    form_setup_accept_text(run, "Updated week batch rule.\n");
}

void form_setup_apply_week_add(form_setup_run *run) {
    form_setup_week_apply(run, 1u);
}

void form_setup_apply_week_remove(form_setup_run *run) {
    form_setup_week_apply(run, 0u);
}

static bool form_setup_story_fields(form_setup_run *run, uint64_t *raw_route, uint64_t *raw_channel, bool *story) {
    args_keys keys = {.names = WEEK_STORY_KEYS, .count = sizeof WEEK_STORY_KEYS / sizeof WEEK_STORY_KEYS[0]};
    args_field route_field = {"route_id", "Refused: route_id is required (0..64).\n",
                              "Refused: route_id must be 0..64.\n", "Refused: route_id must be 0..64.\n", 0,
                              EDITORIAL_ROUTES_MAX};
    args_field channel_field = {"channel", "Refused: channel is required (1..16).\n",
                                "Refused: channel must be 1..16.\n", "Refused: channel must be 1..16.\n", 1,
                                EDITORIAL_CHANNELS_MAX};
    args_field story_field = {"story", "Refused: story boolean is required.\n",
                              "Refused: story must be true or false.\n", "Refused: story must be true or false.\n",
                              0, 0};
    args_known(&run->args, &keys);
    if (args_u64(&run->args, &route_field, raw_route) != ARGS_GIVEN) return false;
    if (args_u64(&run->args, &channel_field, raw_channel) != ARGS_GIVEN) return false;
    if (args_bool(&run->args, &story_field, story) != ARGS_GIVEN) return false;
    return !args_failing(&run->args);
}

static bool form_setup_story_valid(const editorial_route_story_set *item) {
    if (item->route_id > EDITORIAL_ROUTES_MAX) return false;
    if (item->channel < 1u || item->channel > EDITORIAL_CHANNELS_MAX) return false;
    return item->story <= 1u;
}

static bool form_setup_story_parse(form_setup_run *run, editorial_route_story_set *item) {
    uint64_t raw_route = 0u;
    uint64_t raw_channel = 0u;
    bool story = false;
    if (!form_setup_story_fields(run, &raw_route, &raw_channel, &story)) return false;
    if (raw_route > EDITORIAL_ROUTES_MAX) return false;
    if (raw_channel < 1u || raw_channel > EDITORIAL_CHANNELS_MAX) return false;
    item->route_id = form_setup_week_byte(raw_route);
    item->channel = form_setup_week_byte(raw_channel);
    item->story = story ? 1u : 0u;
    return form_setup_story_valid(item);
}

void form_setup_apply_story(form_setup_run *run) {
    editorial_route_story_set item;
    memset(&item, 0, sizeof item);
    if (!form_setup_story_parse(run, &item)) {
        form_setup_refuse(run, FORM_SETUP_REASON_OUT_OF_RANGE,
                          "Refused: route_story needs route_id 0..64, channel 1..16 and story boolean.\n");
        return;
    }
    if (!form_setup_emit_route_story(run->out, &item)) return;
    form_setup_accept_text(run, "Updated route story setting.\n");
}
