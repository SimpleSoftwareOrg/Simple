#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"

static const char *const SHOW_KEYS[1] = {"channel"};
static const char *const SWITCH_KEYS[3] = {"channel", "enabled", "old_publisher_stopped"};
static const char *const WATCH_KEYS[6] = {
    "first_delay_s", "repeat_s", "watch_days", "channel", "pub_id", "until_utc"};

static const args_field FIELD_CHANNEL_OPT = {
    .name = "channel", .wrong = "Refused: channel must be an integer between 1 and 16.\n",
    .bad = "Refused: channel must be between 1 and 16.\n", .low = 1, .high = CHANNELS_CHANNELS_MAX};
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
static const args_field FIELD_FIRST = {
    .name = "first_delay_s", .wrong = "Refused: first_delay_s must be 60 to 86400 seconds.\n",
    .bad = "Refused: first_delay_s must be 60 to 86400 seconds.\n",
    .low = CHANNELS_WATCH_FIRST_MIN_S, .high = CHANNELS_WATCH_FIRST_MAX_S};
static const args_field FIELD_REPEAT = {
    .name = "repeat_s", .wrong = "Refused: repeat_s must be 300 to 604800 seconds.\n",
    .bad = "Refused: repeat_s must be 300 to 604800 seconds.\n",
    .low = CHANNELS_WATCH_REPEAT_MIN_S, .high = CHANNELS_WATCH_REPEAT_MAX_S};
static const args_field FIELD_DAYS = {
    .name = "watch_days", .wrong = "Refused: watch_days must be 1 to 90 days.\n",
    .bad = "Refused: watch_days must be 1 to 90 days.\n",
    .low = CHANNELS_WATCH_DAYS_MIN, .high = CHANNELS_WATCH_DAYS_MAX};
static const args_field FIELD_PUB_ID = {
    .name = "pub_id", .wrong = "Refused: pub_id must be 32 lowercase hex characters.\n",
    .bad = "Refused: pub_id must be 32 lowercase hex characters.\n"};
static const args_field FIELD_UNTIL = {
    .name = "until_utc", .wrong = "Refused: until_utc must be a positive Unix timestamp.\n",
    .bad = "Refused: until_utc must be a positive Unix timestamp.\n", .low = 1, .high = INT64_MAX};

static bool chan_setup_names_place(const posting_content_state *content, uint8_t channel, uint32_t idx) {
    const posting_route_row *route = &content->places.routes[idx];
    return route->used != 0u && route->enabled != 0u && route->channel == channel && route->kind_mask != 0u &&
           posting_route_names_place(&content->places.route_slot_ids[idx]);
}

static bool chan_setup_has_route_and_ids(const posting_content_state *content, uint8_t channel,
                                         bool *has_route, bool *has_ids) {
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

typedef struct chan_setup_watch_req {
    channels_watch_config cfg;
    channels_watch_until_set until_ev;
    bool has_pol;
    bool has_until;
    bool bad;
    uint8_t reserved[5];
} chan_setup_watch_req;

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
    if (slot->enabled == 0u) {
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

static void chan_setup_apply_switch(chan_setup_run *run, const channels_switch_set *item) {
    chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED};
    spec.text = chan_setup_switch_text(run, item);
    if (!chan_setup_emit_switch_set(run->out, item)) return;
    chan_setup_finish(run, &spec);
}

void chan_setup_do_switch(chan_setup_run *run) {
    args_keys keys = {.names = SWITCH_KEYS, .count = 3u};
    uint64_t raw_ch = 0u;
    bool enabled = false, old_stopped = false;
    channels_switch_set item = {.person = run->call->ticket.person};
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &raw_ch);
    (void)args_bool(run->reader, &FIELD_ENABLED, &enabled);
    (void)args_bool(run->reader, &FIELD_OLD_STOP, &old_stopped);
    if (args_failing(run->reader) || !chan_setup_narrow_u8(raw_ch, &item.channel)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: switch_set requires channel 1..16 and enabled boolean.\n");
        return;
    }
    if (enabled && !chan_setup_switch_ready(run, item.channel, old_stopped)) return;
    item.enabled = enabled ? 1u : 0u;
    chan_setup_apply_switch(run, &item);
}

static uint32_t chan_setup_watch_links_used(const chan_watch_book *watch) {
    uint32_t used = 0u;
    for (uint32_t index = 0u; index < CHAN_WATCH_LINK_CAP; index++) {
        if (watch->links[index].used != 0u) used += 1u;
    }
    return used;
}

static bool chan_setup_read_policy(args_reader *reader, channels_watch_config *cfg, bool *has_pol, bool *bad) {
    uint64_t first = 0u, repeat = 0u, days = 0u;
    args_rc got_f = args_u64(reader, &FIELD_FIRST, &first);
    args_rc got_r = args_u64(reader, &FIELD_REPEAT, &repeat);
    args_rc got_d = args_u64(reader, &FIELD_DAYS, &days);
    bool any = got_f != ARGS_ABSENT || got_r != ARGS_ABSENT || got_d != ARGS_ABSENT;
    bool all = got_f == ARGS_GIVEN && got_r == ARGS_GIVEN && got_d == ARGS_GIVEN;
    *has_pol = all;
    if (!any) return true;
    if (!all || !chan_setup_narrow_u32(first, &cfg->first_delay_s) ||
        !chan_setup_narrow_u32(repeat, &cfg->repeat_s) ||
        !chan_setup_narrow_u16(days, &cfg->watch_days)) {
        *bad = true;
        return false;
    }
    return true;
}

static bool chan_setup_until_valid(uint64_t raw_ch, core_str_t pub_hex, int64_t until_utc,
                                   channels_watch_until_set *item) {
    if (!chan_setup_narrow_u8(raw_ch, &item->channel) || !chan_setup_parse_hex_id(pub_hex, item->pub_id)) return false;
    if (chan_setup_all_zero(item->pub_id, CHANNELS_ID_BYTES) || until_utc <= 0) return false;
    item->until_utc = until_utc;
    return true;
}

static bool chan_setup_read_until(args_reader *reader, channels_watch_until_set *item, bool *has_until, bool *bad) {
    uint64_t raw_ch = 0u;
    core_str_t pub_hex = {0};
    int64_t until_utc = 0;
    args_rc got_c = args_u64(reader, &FIELD_CHANNEL_OPT, &raw_ch);
    args_rc got_p = args_string(reader, &FIELD_PUB_ID, &pub_hex);
    args_rc got_u = args_i64(reader, &FIELD_UNTIL, &until_utc);
    bool any = got_c != ARGS_ABSENT || got_p != ARGS_ABSENT || got_u != ARGS_ABSENT;
    *has_until = got_c == ARGS_GIVEN && got_p == ARGS_GIVEN && got_u == ARGS_GIVEN;
    if (!any) return true;
    if (!*has_until || !chan_setup_until_valid(raw_ch, pub_hex, until_utc, item)) { *bad = true; return false; }
    return true;
}

static uint8_t chan_setup_watch_kind(const chan_setup_watch_req *req) {
    if (req->has_pol && req->has_until) return CHAN_SETUP_SET_WATCH_BOTH;
    return req->has_pol ? CHAN_SETUP_SET_WATCH_CONFIG : CHAN_SETUP_SET_WATCH_UNTIL;
}

static bool chan_setup_check_watch_until(chan_setup_run *run, const chan_setup_watch_req *req) {
    if (!req->has_until) return true;
    if (chan_setup_watch_links_used(run->facts.watch) >= CHAN_WATCH_LINK_CAP) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_REFUSED, CHAN_SETUP_REASON_FULL,
                               "Refused: watch links table is full (max 1024).\n");
        return false;
    }
    chan_setup_hash_bytes(req->until_ev.pub_id, CHANNELS_ID_BYTES, run->value_hash);
    run->has_hash = 1u;
    return true;
}

static void chan_setup_emit_watch(chan_setup_run *run, const chan_setup_watch_req *req) {
    chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED, .text = "Updated watch settings.\n"};
    run->setting = chan_setup_watch_kind(req);
    if (!chan_setup_check_watch_until(run, req)) return;
    if (req->has_pol && !chan_setup_emit_watch_config(run->out, &req->cfg)) return;
    if (req->has_until && !chan_setup_emit_watch_until_set(run->out, &req->until_ev)) return;
    chan_setup_finish(run, &spec);
}

void chan_setup_do_watch(chan_setup_run *run) {
    args_keys keys = {.names = WATCH_KEYS, .count = 6u};
    chan_setup_watch_req req = {.cfg = {.person = run->call->ticket.person}};
    (void)args_known(run->reader, &keys);
    (void)chan_setup_read_policy(run->reader, &req.cfg, &req.has_pol, &req.bad);
    (void)chan_setup_read_until(run->reader, &req.until_ev, &req.has_until, &req.bad);
    if (req.bad || args_failing(run->reader) || (!req.has_pol && !req.has_until)) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: provide all 3 watch policy fields or all 3 watch_until fields.\n");
        return;
    }
    chan_setup_emit_watch(run, &req);
}

static void chan_setup_show_one(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t channel) {
    const posting_content_channel *slot = &facts->content->channels[channel - 1u];
    const chan_sync_channel *sync = chan_sync_channel_of(facts->sync, channel);
    bool has_route = false, has_ids = false;
    (void)chan_setup_has_route_and_ids(facts->content, channel, &has_route, &has_ids);
    if (slot->has_desc == 0u && slot->has_set == 0u && (sync == NULL || sync->switch_on == 0u)) return;
    chan_setup_buf_kv(buf, "  ch=", channel);
    chan_setup_buf_kv(buf, " mode=", slot->mode);
    chan_setup_buf_kv(buf, " enabled=", slot->enabled);
    chan_setup_buf_kv(buf, " desc=", slot->has_desc);
    chan_setup_buf_kv(buf, " service=", slot->desc.service);
    chan_setup_buf_kv(buf, " route=", has_route ? 1u : 0u);
    chan_setup_buf_kv(buf, " ids=", has_ids ? 1u : 0u);
    chan_setup_buf_kv(buf, " switch=", sync != NULL ? sync->switch_on : 0u);
    chan_setup_buf_kv(buf, " halted=", sync != NULL ? sync->halted : 0u);
    chan_setup_put_no_place(buf, facts->content, channel);
    chan_setup_buf_raw(buf, "\n", 1u);
}

static void chan_setup_show_channels(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t filter) {
    size_t before = buf->used;
    if (filter > 0u) {
        chan_setup_show_one(buf, facts, filter);
        if (buf->used == before) chan_setup_buf_cstr(buf, "This channel is not set up yet. An owner starts with posting_channel_set.\n");
        return;
    }
    for (uint8_t ch_num = 1u; ch_num <= CHANNELS_CHANNELS_MAX; ch_num++) {
        chan_setup_show_one(buf, facts, ch_num);
    }
    if (buf->used == before) chan_setup_put_no_channel(buf);
}

static void chan_setup_show_all(chan_setup_buf *buf, const chan_setup_facts *facts, uint8_t filter) {
    chan_watch_policy pol = chan_watch_policy_of(facts->watch);
    chan_setup_buf_kv(buf, "watch: first_delay_s=", pol.first_delay_s);
    chan_setup_buf_kv(buf, " repeat_s=", pol.repeat_s);
    chan_setup_buf_kv(buf, " watch_days=", pol.watch_days);
    chan_setup_buf_raw(buf, "\n", 1u);
    chan_setup_show_channels(buf, facts, filter);
}

void chan_setup_do_show(chan_setup_run *run) {
    args_keys keys = {.names = SHOW_KEYS, .count = 1u};
    uint64_t raw_ch = 0u;
    uint8_t filter = 0u;
    args_rc got_ch;
    chan_setup_buf buf = {.data = run->scratch->reply_buf, .cap = CHAN_SETUP_REPLY_BYTES - 16u};
    chan_setup_audit_spec spec = {.outcome = CHANNELS_SETUP_OUTCOME_ALLOWED, .text = run->scratch->reply_buf};
    (void)args_known(run->reader, &keys);
    got_ch = args_u64(run->reader, &FIELD_CHANNEL_OPT, &raw_ch);
    if (args_failing(run->reader) || (got_ch == ARGS_GIVEN && !chan_setup_narrow_u8(raw_ch, &filter))) {
        chan_setup_finish_fail(run, CHANNELS_SETUP_OUTCOME_INVALID, CHAN_SETUP_REASON_BAD_ARGS,
                               "Refused: channel must be between 1 and 16.\n");
        return;
    }
    chan_setup_show_all(&buf, &run->facts, filter);
    buf.data[buf.used] = '\0';
    chan_setup_finish(run, &spec);
}
