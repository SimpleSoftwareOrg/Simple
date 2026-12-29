#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/view/rows/rows.h"

static chan_setup_state chan_bench_owners_state;
static chan_sync_book chan_bench_sync_state;
static chan_watch_book chan_bench_watch_state;
static posting_content_state chan_bench_content_state;

static _Alignas(16) unsigned char chan_bench_area[CHAN_SETUP_BENCH_AREA];
static _Alignas(16) unsigned char chan_bench_journal[CHAN_SETUP_BENCH_JOURNAL];
static _Alignas(16) unsigned char chan_bench_scratch[sizeof(chan_setup_scratch) * 2u];
static _Alignas(8) unsigned char chan_bench_sent[CALL_REQUEST_BYTES + CALL_ARGS_MAX];
static _Alignas(8) unsigned char chan_bench_evbuf[512];

static const ev_selector chan_stub_sync_sel[] = {{.name = "channels.sync", .bytes = sizeof(chan_sync_book)}};
static const ev_selector chan_stub_watch_sel[] = {{.name = "channels.watch", .bytes = sizeof(chan_watch_book)}};
static const ev_selector chan_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_module chan_stub_sync = {
    .name = "channels.sync", .selectors = chan_stub_sync_sel, .selector_count = 1,
    .state_bytes = sizeof(chan_sync_book)};
static const ev_module chan_stub_watch = {
    .name = "channels.watch", .selectors = chan_stub_watch_sel, .selector_count = 1,
    .state_bytes = sizeof(chan_watch_book)};
static const ev_module chan_stub_content = {
    .name = "posting.content", .selectors = chan_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance chan_bench_shared[] = {
    {.module = &chan_stub_content, .state = &chan_bench_content_state,
     .state_bytes = sizeof chan_bench_content_state},
};

static const ev_instance chan_bench_instances[] = {
    {.module = &chan_setup_module, .state = &chan_bench_owners_state,
     .state_bytes = sizeof chan_bench_owners_state},
    {.module = &chan_stub_sync, .state = &chan_bench_sync_state, .state_bytes = sizeof chan_bench_sync_state},
    {.module = &chan_stub_watch, .state = &chan_bench_watch_state, .state_bytes = sizeof chan_bench_watch_state},
};

static const ev_subsystem chan_bench_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = NULL, .instance_count = 0},
    {.name = "channels", .catalog = &channels_catalog, .instances = chan_bench_instances,
     .instance_count = sizeof chan_bench_instances / sizeof chan_bench_instances[0]},
};

static const ev_kind_ref chan_bench_inputs[] = {
    {CHANNELS_CALL_ASKED, &call_asked_entry},
    {CHANNELS_SETUP_AUDITED, &channels_setup_audited_entry},
    {EDITORIAL_SWITCH_AGREED, &editorial_switch_agreed_entry},
    {EDITORIAL_CHANNEL_SET, &editorial_channel_set_entry},
    {EDITORIAL_CHANNEL_DESC, &editorial_channel_desc_entry},
    {POSTING_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {POSTING_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {POSTING_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &people_owners_seeded_entry},
};

static const ev_system chan_bench_system = {
    .name = "posting", .subsystems = chan_bench_subsystems, .subsystem_count = 2, .foreign = &posting_foreign,
    .shared = chan_bench_shared, .shared_count = 1, .inputs = chan_bench_inputs,
    .input_count = sizeof chan_bench_inputs / sizeof chan_bench_inputs[0], .step_bytes = CHAN_SETUP_BENCH_STEP,
};

static bool chan_setup_bench_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool chan_setup_bench_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static bool chan_setup_bench_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

void chan_setup_bench_reset(chan_setup_bench *bench) {
    memset(&chan_bench_owners_state, 0, sizeof chan_bench_owners_state);
    memset(&chan_bench_sync_state, 0, sizeof chan_bench_sync_state);
    memset(&chan_bench_watch_state, 0, sizeof chan_bench_watch_state);
    memset(&chan_bench_content_state, 0, sizeof chan_bench_content_state);
    bench->kit.journal_used = 0;
    bench->kit.bench.next_seq = 1u;
    bench->kit.bench.outputs = 0;
    memset(chan_bench_area, 0, bench->kit.bench.output_bytes);
    bench->kit.bench.output_bytes = 0;
    bench->kit.spoiled = false;
    bench->has_reply = 0u;
    bench->reply_error = 0u;
    bench->reply_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
}

static void chan_setup_bench_seat(evtest_kit *kit) {
    const uint16_t count = evplan_instance_count(&kit->bench.plan, 0u);
    for (uint16_t number = 0u; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit->bench.plan, 0u, number);
        found->view.system = kit->bench.config.system_number;
        if (strcmp(found->module->name, "channels.chan_setup") == 0) kit->bench.instance = number;
    }
}

static bool chan_setup_bench_plan(evtest_kit *kit) {
    evplan_args args;
    kit->bench.system = chan_bench_system;
    kit->bench.systems[0] = &kit->bench.system;
    kit->bench.application = (ev_application){.name = "chan_setup_bench", .systems = kit->bench.systems, .system_count = 1};
    args = (evplan_args){.application = &kit->bench.application, .mode = EVWIRE_BENCH,
                         .tables = {.kinds = kit->bench.kinds, .kind_cap = EVTEST_MAX_KINDS,
                                    .refs = kit->bench.refs, .ref_cap = EVTEST_MAX_REFS,
                                    .instances = kit->bench.instances, .instance_cap = EVTEST_MAX_INSTANCES}};
    if (evplan_build(&kit->bench.plan, &args, NULL) != EVPLAN_OK) return false;
    chan_setup_bench_seat(kit);
    memset(chan_bench_area, 0, sizeof chan_bench_area);
    kit->bench.next_seq = 1u;
    return true;
}

bool chan_setup_bench_open(chan_setup_bench *bench) {
    memset(bench, 0, sizeof *bench);
    chan_setup_bench_reset(bench);
    bench->kit.bench.config = (evtest_config){.system_name = "posting", .subsystem = &chan_bench_subsystems[1],
                                              .module = "channels.chan_setup", .area = chan_bench_area,
                                              .area_bytes = sizeof chan_bench_area, .scratch = chan_bench_scratch,
                                              .scratch_bytes = sizeof chan_bench_scratch, .system_number = 7u,
                                              .foreign = &posting_foreign};
    bench->kit.extra = (evtest_kit_config){.journal = chan_bench_journal, .journal_bytes = sizeof chan_bench_journal,
                                           .step_bytes = CHAN_SETUP_BENCH_STEP, .inputs = chan_bench_inputs,
                                           .input_count = sizeof chan_bench_inputs / sizeof chan_bench_inputs[0]};
    return chan_setup_bench_plan(&bench->kit);
}

chan_setup_state *chan_setup_bench_owners(void) { return &chan_bench_owners_state; }
chan_sync_book *chan_setup_bench_sync(void) { return &chan_bench_sync_state; }
chan_watch_book *chan_setup_bench_watch(void) { return &chan_bench_watch_state; }
posting_content_state *chan_setup_bench_content(void) { return &chan_bench_content_state; }

evtest_rc chan_setup_bench_step(chan_setup_bench *bench, const chan_setup_bench_ev *spec) {
    evtest_event event = {.kind = spec->kind, .len = spec->len, .payload = spec->payload, .time_us = spec->time_us};
    if (bench->kit.journal_used + CHAN_SETUP_BENCH_STEP > sizeof chan_bench_journal) bench->kit.journal_used = 0;
    return evtest_kit_step(&bench->kit, &event);
}

evtest_rc chan_setup_bench_add_person(chan_setup_bench *bench, uint32_t person, const char *name,
                                      const char *email) {
    people_added event = {.person = person};
    size_t name_len = name != NULL ? strlen(name) : 0u;
    size_t email_len = email != NULL ? strlen(email) : 0u;
    uint32_t total = 0u;
    chan_setup_bench_ev spec;
    if (!chan_setup_bench_u16(name_len, &event.name_bytes) ||
        !chan_setup_bench_u16(email_len, &event.email_bytes) ||
        !chan_setup_bench_u32(sizeof event + name_len + email_len, &total) || total > sizeof chan_bench_evbuf) {
        return EVTEST_ARG;
    }
    memcpy(chan_bench_evbuf, &event, sizeof event);
    if (name_len > 0u) memcpy(chan_bench_evbuf + sizeof event, name, name_len);
    if (email_len > 0u) memcpy(chan_bench_evbuf + sizeof event + name_len, email, email_len);
    spec = (chan_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = total,
                                 .payload = chan_bench_evbuf, .time_us = 100};
    return chan_setup_bench_step(bench, &spec);
}

evtest_rc chan_setup_bench_remove_person(chan_setup_bench *bench, uint32_t person, int64_t time_us) {
    people_removed event = {.person = person};
    chan_setup_bench_ev spec = {.kind = POSTING_FOREIGN_PEOPLE_REMOVED, .len = sizeof event,
                                .payload = &event, .time_us = time_us};
    return chan_setup_bench_step(bench, &spec);
}

static bool chan_setup_bench_pack_owners(const char *const *emails, uint8_t count, uint32_t *total_out) {
    people_owners_seeded event = {.count = count};
    uint8_t lens[4] = {0u, 0u, 0u, 0u};
    size_t offset = sizeof event;
    if (count > 4u) return false;
    for (uint8_t idx = 0u; idx < count; idx++) {
        size_t len = strlen(emails[idx]);
        if (!chan_setup_bench_u8(len, &lens[idx]) || offset + len > sizeof chan_bench_evbuf) return false;
        memcpy(chan_bench_evbuf + offset, emails[idx], len);
        offset += len;
    }
    event.email_1_bytes = lens[0]; event.email_2_bytes = lens[1];
    event.email_3_bytes = lens[2]; event.email_4_bytes = lens[3];
    memcpy(chan_bench_evbuf, &event, sizeof event);
    return chan_setup_bench_u32(offset, total_out);
}

evtest_rc chan_setup_bench_seed_owners(chan_setup_bench *bench, const char *const *emails, uint8_t count,
                                       int64_t time_us) {
    uint32_t total = 0u;
    chan_setup_bench_ev spec;
    if (!chan_setup_bench_pack_owners(emails, count, &total)) return EVTEST_ARG;
    spec = (chan_setup_bench_ev){.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .len = total,
                                 .payload = chan_bench_evbuf, .time_us = time_us};
    return chan_setup_bench_step(bench, &spec);
}

posting_content_route_ids chan_setup_bench_place(uint8_t channel) {
    return (posting_content_route_ids){.present = 1u, .count = 1u, .channel = channel, .items = {{.kind = 1u, .len = 4u, .value = {'-', '1', '0', '1'}}}};
}

void chan_setup_bench_seed_ready_channel(uint8_t channel, uint8_t service, bool with_route, bool with_ids) {
    posting_content_channel *slot = &chan_bench_content_state.channels[channel - 1u];
    slot->has_desc = 1u; slot->has_set = 1u; slot->mode = 1u; slot->enabled = 1u;
    slot->desc.channel = channel; slot->desc.mode = 1u; slot->desc.service = service; slot->desc.enabled = 1u;
    if (with_route) {
        chan_bench_content_state.places.routes[0].used = 1u; chan_bench_content_state.places.routes[0].route_id = 1u;
        chan_bench_content_state.places.routes[0].channel = channel; chan_bench_content_state.places.routes[0].enabled = 1u;
        chan_bench_content_state.places.routes[0].kind_mask = 1u;
    }
    if (with_ids) {
        chan_bench_content_state.places.channel_route_ids[channel - 1u] = chan_setup_bench_place(channel);
    }
}

static void chan_setup_bench_capture(chan_setup_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    uint32_t tail_len = 0u, fixed_len = 0u;
    core_buf_t rendered;
    bench->has_reply = 0u; bench->reply_len = 0u;
    memset(bench->reply_text, 0, sizeof bench->reply_text);
    if (!chan_setup_bench_first(bench, CHANNELS_CALL_REPLY, &head, &payload) || head.len < sizeof fixed) return;
    memcpy(&fixed, payload, sizeof fixed);
    (void)chan_setup_bench_u32(sizeof fixed, &fixed_len);
    tail_len = head.len - fixed_len;
    bench->has_reply = 1u; bench->reply_error = fixed.is_error;
    if (tail_len == 0u || tail_len >= sizeof bench->reply_text) return;
    (void)core_buf_init(&rendered, bench->reply_text, sizeof bench->reply_text);
    if (rows_render(payload + fixed_len, tail_len, &rendered) == ROWS_RENDERED) {
        (void)chan_setup_bench_u32(core_buf_len(&rendered), &bench->reply_len);
    }
}

evtest_rc chan_setup_bench_agree(chan_setup_bench *bench, const channels_switch_asked *asked) {
    editorial_switch_agreed agreed = {.conn = asked->conn, .person = asked->person, .channel = asked->channel};
    const chan_setup_bench_ev spec = {.kind = EDITORIAL_SWITCH_AGREED, .len = sizeof agreed, .payload = &agreed,
                                      .time_us = (int64_t)CHAN_SETUP_BENCH_START_UTC * 1000000};
    return chan_setup_bench_step(bench, &spec);
}

static evtest_rc chan_setup_bench_answer_asked(chan_setup_bench *bench) {
    ev_head head;
    const unsigned char *payload = NULL;
    channels_switch_asked asked;
    if (bench->nobody_agrees != 0u || !chan_setup_bench_first(bench, CHANNELS_SWITCH_ASKED, &head, &payload)) return EVTEST_OK;
    if (head.len != sizeof asked) return EVTEST_ARG;
    memcpy(&asked, payload, sizeof asked);
    return chan_setup_bench_agree(bench, &asked);
}

evtest_rc chan_setup_bench_ask_raw(chan_setup_bench *bench, const call_request *req,
                                   const unsigned char *tail, uint32_t tail_len) {
    uint32_t safe = tail_len <= CALL_ARGS_MAX ? tail_len : CALL_ARGS_MAX;
    uint32_t req_len = 0u;
    chan_setup_bench_ev spec;
    evtest_rc rc_val;
    if (!chan_setup_bench_u32(sizeof *req, &req_len)) return EVTEST_ARG;
    memcpy(chan_bench_sent, req, req_len);
    if (safe > 0u && tail != NULL) memcpy(chan_bench_sent + req_len, tail, safe);
    spec = (chan_setup_bench_ev){.kind = CHANNELS_CALL_ASKED, .len = req_len + safe,
                                 .payload = chan_bench_sent, .time_us = (int64_t)CHAN_SETUP_BENCH_START_UTC * 1000000};
    rc_val = chan_setup_bench_step(bench, &spec);
    if (rc_val == EVTEST_OK) rc_val = chan_setup_bench_answer_asked(bench);
    chan_setup_bench_capture(bench);
    return rc_val;
}

evtest_rc chan_setup_bench_ask(chan_setup_bench *bench, const chan_setup_bench_call *call) {
    size_t len = call->args != NULL ? strlen(call->args) : 0u;
    uint32_t args_bytes = 0u;
    call_request req;
    if (!chan_setup_bench_u32(len <= CALL_ARGS_MAX ? len : CALL_ARGS_MAX, &args_bytes)) return EVTEST_ARG;
    req = (call_request){.ticket = {.conn = call->conn != 0u ? call->conn : 11u, .person = call->person,
                                    .tool = call->tool, .caller = call->caller},
                         .starts = 100u, .address = {.system = 7u, .slot = CHANNELS_SCOPE},
                         .args_bytes = args_bytes};
    return chan_setup_bench_ask_raw(bench, &req, (const unsigned char *)call->args, args_bytes);
}

uint32_t chan_setup_bench_count(const chan_setup_bench *bench, uint16_t kind) {
    uint32_t total = 0u;
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) total += 1u;
    }
    return total;
}

bool chan_setup_bench_first(const chan_setup_bench *bench, uint16_t kind, ev_head *head_out,
                            const unsigned char **payload_out) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (evtest_output(&bench->kit.bench, idx, head_out, payload_out) && head_out->kind == kind) return true;
    }
    return false;
}

bool chan_setup_bench_audit(const chan_setup_bench *bench, channels_setup_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!chan_setup_bench_first(bench, CHANNELS_SETUP_AUDITED, &head, &payload) || head.len != sizeof *out) {
        return false;
    }
    memcpy(out, payload, sizeof *out);
    return true;
}

bool chan_setup_bench_records_valid(const chan_setup_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, idx, &head, &payload)) return false;
        if (evcat_entry(&channels_catalog, head.kind) == NULL) return false;
    }
    return true;
}
