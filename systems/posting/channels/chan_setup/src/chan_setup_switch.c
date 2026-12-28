#include <string.h>

#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

static const char *const SWITCH_KEYS[5] = {"channel", "enabled", "old_publisher_stopped", "leaves", "from"};

static const args_field FIELD_CHANNEL = {
    .name = "channel", .missing = "Refused: channel is required (1 to 16).\n",
    .wrong = "Refused: channel must be an integer between 1 and 16.\n",
    .bad = "Refused: channel must be between 1 and 16.\n", .low = 1, .high = CHANNELS_CHANNELS_MAX};
static const args_field FIELD_ENABLED = {
    .name = "enabled", .missing = "Refused: enabled boolean is required.\n",
    .wrong = "Refused: enabled must be true or false.\n", .bad = "Refused: enabled must be true or false.\n"};
static const args_field FIELD_OLD_STOP = {
    .name = "old_publisher_stopped",
    .wrong = "Refused: old_publisher_stopped must be a boolean.\n",
    .bad = "Refused: old_publisher_stopped must be a boolean.\n"};
static const args_field FIELD_LEAVES = {
    .name = "leaves", .wrong = "Refused: leaves must be the code of the list, as text.\n",
    .bad = "Refused: leaves must be the code of the list, as text.\n"};
static const args_field FIELD_FROM = {
    .name = "from", .wrong = "Refused: from must be the number of a line of the list.\n",
    .bad = "Refused: from must be the number of a line of the list.\n", .low = 1, .high = UINT32_MAX};

static bool chan_setup_names_place(const posting_content_state *content, uint8_t channel, uint32_t idx) {
    const posting_route_row *route = &content->places.routes[idx];
    return route->used != 0u && route->enabled != 0u && route->channel == channel && route->kind_mask != 0u &&
           posting_route_names_place(&content->places.route_slot_ids[idx]);
}

bool chan_setup_has_route_and_ids(const posting_content_state *content, uint8_t channel, bool *has_route, bool *has_ids) {
    *has_route = false;
    *has_ids = posting_route_names_place(posting_route_channel_ids(&content->places, channel));
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_ROUTES_CAP; idx++) {
        const posting_route_row *route = &content->places.routes[idx];
        if (route->used == 0u || route->enabled == 0u || route->channel != channel) continue;
        *has_route = true;
        if (chan_setup_names_place(content, channel, idx)) *has_ids = true;
    }
    return *has_route && *has_ids;
}

static bool chan_setup_check_desc(chan_setup_run *run, uint8_t channel) {
    const posting_content_channel *slot = &run->facts.content->channels[channel - 1u];
    if (slot->has_desc == 0u) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_NO_CHANNEL,
                               "Refused: channel descriptor is not set.\n");
        return false;
    }
    if (slot->mode != EDITORIAL_MODE_API || slot->desc.service < 1u || slot->desc.service > CHANNELS_SERVICES_MAX) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_NOT_API,
                               "Refused: publish switch requires an API channel with service 1..8.\n");
        return false;
    }
    if (slot->enabled == 0u || chan_sync_is_shut(chan_sync_channel_of(run->facts.sync, channel))) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_DISABLED,
                               "Refused: channel must be enabled before turning the publish switch on.\n");
        return false;
    }
    return true;
}

static bool chan_setup_fail_switch(chan_setup_run *run, uint8_t reason, const char *msg) {
    chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, reason, msg);
    return false;
}

static bool chan_setup_switch_ready(chan_setup_run *run, uint8_t channel, bool old_stopped) {
    bool has_route = false, has_ids = false;
    if (!chan_setup_check_desc(run, channel)) return false;
    (void)chan_setup_has_route_and_ids(run->facts.content, channel, &has_route, &has_ids);
    if (!has_route) {
        return chan_setup_fail_switch(run, CHAN_SETUP_REASON_NO_ROUTE,
                                      "Refused: channel needs an enabled route before turning the publish switch on.\n");
    }
    if (!has_ids) {
        return chan_setup_fail_switch(run, CHAN_SETUP_REASON_NO_IDS,
                                      "Refused: channel needs far-side ids before turning the publish switch on. Set them with"
                                      " route_ids_set, route_id 0.\n");
    }
    if (!old_stopped) {
        return chan_setup_fail_switch(run, CHAN_SETUP_REASON_OLD_ACTIVE,
                                      "Refused: confirm old_publisher_stopped=true before turning the publish switch on.\n");
    }
    return true;
}

static const char *chan_setup_switch_text(chan_setup_run *run, const channels_switch_set *item) {
    chan_setup_buf buf = {.data = run->scratch->reply_buf, .cap = CHAN_SETUP_REPLY_BYTES - 16u};
    const chan_sync_channel *sync = chan_sync_channel_of(run->facts.sync, item->channel);
    if (item->enabled == 0u || sync == NULL || sync->halted == 0u) return "Updated publish switch.\n";
    chan_setup_buf_kv(&buf, "Channel ", item->channel);
    chan_setup_buf_cstr(&buf, " was stopped (");
    chan_setup_buf_cstr(&buf, chan_setup_halt_word(run->facts.sync, item->channel));
    chan_setup_buf_cstr(&buf, ") and runs again now; it stops again with a new alert if the cause is still there.\n");
    buf.data[buf.used] = '\0';
    return run->scratch->reply_buf;
}

static void chan_setup_say_switched(chan_setup_run *run, const channels_switch_set *item) {
    chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED};
    spec.text = chan_setup_switch_text(run, item);
    chan_setup_finish(run, &spec);
}

static void chan_setup_switch_off(chan_setup_run *run, uint8_t channel) {
    const channels_switch_set item = {.person = run->call->ticket.person, .channel = channel, .enabled = 0u};
    if (chan_setup_emit_switch_set(run->out, &item)) chan_setup_say_switched(run, &item);
}

static void chan_setup_switch_on(chan_setup_run *run, const editorial_switch_agreed *agreed) {
    const channels_switch_set item = {.person = agreed->person, .channel = agreed->channel, .enabled = 1u};
    if (chan_setup_emit_switch_set(run->out, &item)) chan_setup_say_switched(run, &item);
}

static bool chan_setup_runs_already(const chan_setup_run *run, uint8_t channel) {
    const chan_sync_channel *sync = chan_sync_channel_of(run->facts.sync, channel);
    return sync != NULL && sync->switch_on != 0u && sync->halted == 0u;
}

static void chan_setup_say_already(chan_setup_run *run, uint8_t channel) {
    chan_setup_buf buf = {.data = run->scratch->reply_buf, .cap = CHAN_SETUP_REPLY_BYTES - 16u};
    const chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED, .text = run->scratch->reply_buf};
    chan_setup_buf_kv(&buf, "Channel ", channel);
    chan_setup_buf_cstr(&buf, " is on already; nothing was changed.\n");
    buf.data[buf.used] = '\0';
    chan_setup_finish(run, &spec);
}

static bool chan_setup_read_code(chan_setup_run *run, channels_switch_asked *asked) {
    core_str_t code = {0};
    uint64_t from = 1u;
    asked->has_code = args_string(run->reader, &FIELD_LEAVES, &code) == ARGS_GIVEN ? 1u : 0u;
    (void)args_u64(run->reader, &FIELD_FROM, &from);
    if (code.len == sizeof asked->code) memcpy(asked->code, code.ptr, sizeof asked->code);
    return !args_failing(run->reader) && chan_setup_narrow_u32(from, &asked->from);
}

static void chan_setup_ask_switch(chan_setup_run *run, channels_switch_asked *asked) {
    if (chan_setup_runs_already(run, asked->channel)) {
        chan_setup_say_already(run, asked->channel);
        return;
    }
    asked->conn = run->call->ticket.conn;
    asked->person = run->call->ticket.person;
    (void)chan_setup_emit_switch_asked(run->out, asked);
}

void chan_setup_do_switch(chan_setup_run *run) {
    const args_keys keys = {.names = SWITCH_KEYS, .count = sizeof SWITCH_KEYS / sizeof SWITCH_KEYS[0]};
    uint64_t raw_channel = 0u;
    channels_switch_asked asked = {0};
    bool enabled = false;
    bool old_stopped = false;
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &raw_channel);
    (void)args_bool(run->reader, &FIELD_ENABLED, &enabled);
    (void)args_bool(run->reader, &FIELD_OLD_STOP, &old_stopped);
    if (!chan_setup_read_code(run, &asked) || !chan_setup_narrow_u8(raw_channel, &asked.channel)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: switch_set takes channel 1..16, enabled, and leaves and from of the list.\n");
        return;
    }
    if (!enabled) chan_setup_switch_off(run, asked.channel);
    else if (chan_setup_switch_ready(run, asked.channel, old_stopped)) chan_setup_ask_switch(run, &asked);
}

void chan_setup_do_agreed(chan_setup_run *run, const editorial_switch_agreed *agreed) {
    if (chan_setup_switch_ready(run, agreed->channel, true)) chan_setup_switch_on(run, agreed);
}
