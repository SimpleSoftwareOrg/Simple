#include <string.h>

#include "systems/posting/assist/desk_setup/src/desk_setup_internal.h"

static const char *const SHOW_KEYS[1] = {"channel"};
static const char *const CALLER_KEYS[2] = {"person", "enabled"};
static const char *const SITE_KEYS[3] = {"channel", "site_id", "flags"};
static const char *const LEASE_KEYS[1] = {"lease_minutes"};
static const char *const PLAYBOOK_KEYS[3] = {"channel", "name", "playbook_hash"};

static const args_field FIELD_CHANNEL_OPT = {
    .name = "channel", .wrong = "Refused: channel must be an integer between 1 and 16.\n",
    .bad = "Refused: channel must be between 1 and 16.\n", .low = 1, .high = ASSIST_CHANNELS_MAX};
static const args_field FIELD_CHANNEL = {
    .name = "channel", .missing = "Refused: channel is required (1 to 16).\n",
    .wrong = "Refused: channel must be an integer between 1 and 16.\n",
    .bad = "Refused: channel must be between 1 and 16.\n", .low = 1, .high = ASSIST_CHANNELS_MAX};
static const args_field FIELD_PERSON = {
    .name = "person", .missing = "Refused: person is required (1 to 4294967295).\n",
    .wrong = "Refused: person must be an integer between 1 and 4294967295.\n",
    .bad = "Refused: person must be between 1 and 4294967295.\n", .low = 1, .high = UINT32_MAX};
static const args_field FIELD_ENABLED = {
    .name = "enabled", .missing = "Refused: enabled boolean is required.\n",
    .wrong = "Refused: enabled must be true or false.\n", .bad = "Refused: enabled must be true or false.\n"};
static const args_field FIELD_SITE = {
    .name = "site_id", .missing = "Refused: site_id is required (1 to 65535).\n",
    .wrong = "Refused: site_id must be between 1 and 65535.\n",
    .bad = "Refused: site_id must be between 1 and 65535.\n", .low = 1, .high = UINT16_MAX};
static const args_field FIELD_FLAGS = {
    .name = "flags", .missing = "Refused: flags is required (0 to 3).\n",
    .wrong = "Refused: flags must be between 0 and 3.\n",
    .bad = "Refused: flags must be between 0 and 3.\n", .low = 0, .high = ASSIST_DESK_FLAGS_MAX};
static const args_field FIELD_LEASE = {
    .name = "lease_minutes", .missing = "Refused: lease_minutes is required (1 to 120).\n",
    .wrong = "Refused: lease_minutes must be between 1 and 120.\n",
    .bad = "Refused: lease_minutes must be between 1 and 120.\n",
    .low = ASSIST_DESK_LEASE_MIN, .high = ASSIST_DESK_LEASE_MAX};
static const args_field FIELD_PB_NAME = {
    .name = "name", .missing = "Refused: playbook name is required (1 to 32 bytes, [a-z][a-z0-9_]*).\n",
    .wrong = "Refused: playbook name must be a string ([a-z][a-z0-9_]*, 1..32 bytes).\n",
    .bad = "Refused: playbook name must match [a-z][a-z0-9_]* (1..32 bytes).\n"};
static const args_field FIELD_PB_HASH = {
    .name = "playbook_hash", .missing = "Refused: playbook_hash is required (64 lowercase hex chars).\n",
    .wrong = "Refused: playbook_hash must be 64 lowercase hex chars.\n",
    .bad = "Refused: playbook_hash must be 64 lowercase hex chars and non-zero.\n"};

static void desk_setup_emit_caller(desk_setup_run *run, const assist_desk_caller_set *item) {
    desk_setup_audit_spec spec = {.outcome = ASSIST_SETUP_OUTCOME_ALLOWED, .text = "Updated desk caller.\n"};
    if (item->enabled != 0u && !desk_ask_caller_allowed(run->facts.ask, item->person) &&
        desk_ask_caller_count(run->facts.ask) >= DESK_ASK_CALLERS_CAP) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_REFUSED, DESK_SETUP_REASON_FULL,
                               "Refused: desk callers list is full (max 16).\n");
        return;
    }
    if (!desk_setup_emit_caller_set(run->out, item)) return;
    desk_setup_finish(run, &spec);
}

void desk_setup_do_caller(desk_setup_run *run) {
    args_keys keys = {.names = CALLER_KEYS, .count = sizeof CALLER_KEYS / sizeof CALLER_KEYS[0]};
    uint64_t raw_person = 0u;
    bool enabled = false;
    assist_desk_caller_set item = {0};
    args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_PERSON, &raw_person);
    (void)args_bool(run->reader, &FIELD_ENABLED, &enabled);
    if (args_failing(run->reader) || !desk_setup_narrow_u32(raw_person, &item.person)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_BAD_ARGS,
                               "Refused: desk_caller_set requires person >= 1 and enabled boolean.\n");
        return;
    }
    item.enabled = enabled ? 1u : 0u;
    desk_setup_emit_caller(run, &item);
}

void desk_setup_do_site(desk_setup_run *run) {
    args_keys keys = {.names = SITE_KEYS, .count = sizeof SITE_KEYS / sizeof SITE_KEYS[0]};
    uint64_t raw_ch = 0u, raw_site = 0u, raw_flags = 0u;
    assist_desk_site_set item = {0};
    desk_setup_audit_spec spec = {.outcome = ASSIST_SETUP_OUTCOME_ALLOWED, .text = "Updated desk site.\n"};
    args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &raw_ch);
    (void)args_u64(run->reader, &FIELD_SITE, &raw_site);
    (void)args_u64(run->reader, &FIELD_FLAGS, &raw_flags);
    if (args_failing(run->reader) || !desk_setup_narrow_u8(raw_ch, &item.channel) ||
        !desk_setup_narrow_u16(raw_site, &item.site_id) || !desk_setup_narrow_u8(raw_flags, &item.flags)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_OUT_OF_RANGE,
                               "Refused: desk_site_set requires channel 1..16, site_id 1..65535, flags 0..3.\n");
        return;
    }
    if (!desk_setup_emit_site_set(run->out, &item)) return;
    desk_setup_finish(run, &spec);
}

void desk_setup_do_lease(desk_setup_run *run) {
    args_keys keys = {.names = LEASE_KEYS, .count = 1u};
    uint64_t raw_min = 0u;
    assist_desk_lease_minutes_set item = {0};
    desk_setup_audit_spec spec = {.outcome = ASSIST_SETUP_OUTCOME_ALLOWED, .text = "Updated desk lease minutes.\n"};
    args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_LEASE, &raw_min);
    if (args_failing(run->reader) || !desk_setup_narrow_u32(raw_min, &item.lease_minutes)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_OUT_OF_RANGE,
                               "Refused: lease_minutes must be between 1 and 120.\n");
        return;
    }
    if (!desk_setup_emit_lease_set(run->out, &item)) return;
    desk_setup_finish(run, &spec);
}

static void desk_setup_emit_playbook(desk_setup_run *run, const assist_playbook_set *item, core_str_t name) {
    unsigned char *tail;
    desk_setup_audit_spec spec = {.outcome = ASSIST_SETUP_OUTCOME_ALLOWED, .text = "Updated channel playbook.\n"};
    memcpy(run->value_hash, item->playbook_hash, ASSIST_HASH_BYTES);
    run->has_hash = 1u;
    tail = desk_setup_emit_playbook_set(run->out, item, item->name_bytes);
    if (tail == NULL) return;
    memcpy(tail, name.ptr, item->name_bytes);
    ev_commit(run->out);
    desk_setup_finish(run, &spec);
}

void desk_setup_do_playbook(desk_setup_run *run) {
    args_keys keys = {.names = PLAYBOOK_KEYS, .count = sizeof PLAYBOOK_KEYS / sizeof PLAYBOOK_KEYS[0]};
    uint64_t raw_ch = 0u;
    core_str_t name = {0}, hex = {0};
    assist_playbook_set item = {0};
    args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_CHANNEL, &raw_ch);
    (void)args_string(run->reader, &FIELD_PB_NAME, &name);
    (void)args_string(run->reader, &FIELD_PB_HASH, &hex);
    if (args_failing(run->reader) || !desk_setup_narrow_u8(raw_ch, &item.channel) ||
        !desk_setup_valid_playbook_name(name) || !desk_setup_parse_hex_hash(hex, item.playbook_hash)) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_BAD_ARGS,
                               "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n");
        return;
    }
    (void)desk_setup_narrow_u8(name.len, &item.name_bytes);
    desk_setup_emit_playbook(run, &item, name);
}

enum {
    DESK_SHOW_NUMBER_BYTES = 10,
    DESK_SHOW_SITE_BYTES = 5,
    DESK_SHOW_SMALL_BYTES = 3,
    DESK_SHOW_HASH_BYTES = 8,
    DESK_SHOW_HEAD_BYTES = sizeof "desk: lease_minutes= callers=\n" + 2u * DESK_SHOW_NUMBER_BYTES,
    DESK_SHOW_CALLER_BYTES = sizeof "  caller=\n" - 1u + DESK_SHOW_NUMBER_BYTES,
    DESK_SHOW_CHANNEL_BYTES = sizeof "  ch= site= flags= playbook= hash=\n" - 1u + DESK_SHOW_SITE_BYTES + 2u * DESK_SHOW_SMALL_BYTES +
                              ASSIST_PLAYBOOK_NAME_MAX + 2u * DESK_SHOW_HASH_BYTES
};

_Static_assert(DESK_SHOW_HEAD_BYTES + DESK_ASK_CALLERS_CAP * DESK_SHOW_CALLER_BYTES + ASSIST_CHANNELS_MAX * DESK_SHOW_CHANNEL_BYTES
                       <= DESK_SETUP_REPLY_TEXT_MAX,
               "every caller and every channel fit the answer");

static void desk_setup_show_channel(desk_setup_buf *buf, const desk_setup_facts *facts, uint8_t channel) {
    const desk_ask_site *site = &facts->ask->sites[channel - 1u];
    const desk_playbook_slot *pb_slot = &facts->jobs->playbooks[channel - 1u];
    if (site->present == 0u && pb_slot->present == 0u) return;
    desk_setup_buf_kv(buf, "  ch=", channel);
    if (site->present != 0u) {
        desk_setup_buf_kv(buf, " site=", site->site_id);
        desk_setup_buf_kv(buf, " flags=", site->flags);
    }
    if (pb_slot->present != 0u && pb_slot->name_bytes <= ASSIST_PLAYBOOK_NAME_MAX) {
        desk_setup_buf_cstr(buf, " playbook=");
        desk_setup_buf_raw(buf, pb_slot->playbook_name, pb_slot->name_bytes);
        desk_setup_buf_cstr(buf, " hash=");
        desk_setup_buf_hex(buf, pb_slot->playbook_hash, DESK_SHOW_HASH_BYTES);
    }
    desk_setup_buf_raw(buf, "\n", 1u);
}

static void desk_setup_show_all(desk_setup_buf *buf, const desk_setup_facts *facts, uint8_t filter) {
    desk_setup_buf_kv(buf, "desk: lease_minutes=", desk_ask_lease_minutes(facts->ask));
    desk_setup_buf_kv(buf, " callers=", desk_ask_caller_count(facts->ask));
    desk_setup_buf_raw(buf, "\n", 1u);
    for (uint32_t idx = 0u; idx < DESK_ASK_CALLERS_CAP; idx++) {
        if (facts->ask->callers[idx].used == 0u || facts->ask->callers[idx].enabled == 0u) continue;
        desk_setup_buf_kv(buf, "  caller=", facts->ask->callers[idx].person);
        desk_setup_buf_raw(buf, "\n", 1u);
    }
    if (filter > 0u) { desk_setup_show_channel(buf, facts, filter); return; }
    for (uint8_t ch_num = 1u; ch_num <= ASSIST_CHANNELS_MAX; ch_num++) {
        desk_setup_show_channel(buf, facts, ch_num);
    }
}

void desk_setup_do_show(desk_setup_run *run) {
    args_keys keys = {.names = SHOW_KEYS, .count = 1u};
    uint64_t raw_ch = 0u;
    uint8_t filter = 0u;
    args_rc got_ch;
    desk_setup_buf buf = {.data = run->scratch->reply_buf, .cap = DESK_SETUP_REPLY_TEXT_MAX};
    desk_setup_audit_spec spec = {.outcome = ASSIST_SETUP_OUTCOME_ALLOWED, .text = run->scratch->reply_buf};
    args_known(run->reader, &keys);
    got_ch = args_u64(run->reader, &FIELD_CHANNEL_OPT, &raw_ch);
    if (args_failing(run->reader) || (got_ch == ARGS_GIVEN && !desk_setup_narrow_u8(raw_ch, &filter))) {
        desk_setup_finish_fail(run, ASSIST_SETUP_OUTCOME_INVALID, DESK_SETUP_REASON_BAD_ARGS,
                               "Refused: channel must be between 1 and 16.\n");
        return;
    }
    desk_setup_show_all(&buf, &run->facts, filter);
    buf.data[buf.used] = '\0';
    desk_setup_finish(run, &spec);
}
