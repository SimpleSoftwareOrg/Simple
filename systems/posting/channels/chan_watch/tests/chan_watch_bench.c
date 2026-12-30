#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { CHAN_WATCH_BENCH_AREA_BYTES = 1048576, CHAN_WATCH_BENCH_JOURNAL_BYTES = 16777216, CHAN_WATCH_BENCH_MICROS = 1000000 };

static _Alignas(8) unsigned char bench_area[CHAN_WATCH_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[CHAN_WATCH_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[CHAN_WATCH_SCRATCH_BYTES];
static chan_watch_state bench_state;
static evtest_kit bench_kit;
static bool bench_opened;
static int64_t bench_time_us = (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S * CHAN_WATCH_BENCH_MICROS;
static uint32_t bench_at_s;

static const ev_entry *const bench_foreign_entries[] = {
    &editorial_pub_live_entry,
    &editorial_pub_failed_entry,
    &editorial_post_withdrawn_entry,
    &editorial_pub_due_entry,
    &editorial_channel_desc_entry,
    &editorial_channel_set_entry,
};

static const ev_catalog bench_foreign = {
    .name = "posting.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = 6,
};

static const ev_bind bench_binds[] = {
    {.slot = 0, .kind = CHAN_WATCH_BENCH_PUB_LIVE_KIND},
    {.slot = 1, .kind = CHAN_WATCH_BENCH_PUB_FAILED_KIND},
    {.slot = 2, .kind = CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND},
    {.slot = 3, .kind = CHAN_WATCH_BENCH_PUB_DUE_KIND},
    {.slot = 4, .kind = CHAN_WATCH_BENCH_CHANNEL_DESC_KIND},
    {.slot = 5, .kind = CHAN_WATCH_BENCH_CHANNEL_SET_KIND},
};

static posting_content_state bench_content_state;

static const ev_selector bench_content_selectors[] = {
    {.name = "posting.content", .offset = 0, .bytes = sizeof(posting_content_state), .folds = NULL, .fold_count = 0},
};

static const ev_module bench_content_module = {
    .name = "posting.content", .selectors = bench_content_selectors, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state),
};

static chan_sync_book bench_sync_state;

static const ev_selector bench_sync_selectors[] = {
    {.name = "channels.sync", .offset = 0, .bytes = sizeof(chan_sync_book), .folds = NULL, .fold_count = 0},
};

static const ev_module bench_sync_module = {
    .name = "channels.sync", .selectors = bench_sync_selectors, .selector_count = 1,
    .state_bytes = sizeof(chan_sync_book),
};

static const ev_instance bench_shared[] = {
    {.module = &bench_content_module, .state = &bench_content_state, .state_bytes = sizeof bench_content_state},
};

static const ev_instance bench_instances[] = {
    {.module = &chan_watch_module, .state = &bench_state, .state_bytes = sizeof bench_state,
     .binds = bench_binds, .bind_count = 6},
    {.module = &bench_sync_module, .state = &bench_sync_state, .state_bytes = sizeof bench_sync_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "channels",
    .catalog = &channels_catalog,
    .instances = bench_instances,
    .instance_count = 2,
};

static const ev_kind_ref bench_inputs[] = {
    {CHANNELS_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_OUTCALL_DONE, &outcall_done_entry},
    {CHANNELS_WATCH_CONFIG, &channels_watch_config_entry},
    {CHANNELS_WATCH_UNTIL_SET, &channels_watch_until_set_entry},
    {CHANNELS_STARTED, &channels_started_entry},
    {CHANNELS_ENDED, &channels_ended_entry},
    {CHAN_WATCH_BENCH_PUB_LIVE_KIND, &editorial_pub_live_entry},
    {CHAN_WATCH_BENCH_PUB_FAILED_KIND, &editorial_pub_failed_entry},
    {CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND, &editorial_post_withdrawn_entry},
    {CHAN_WATCH_BENCH_PUB_DUE_KIND, &editorial_pub_due_entry},
    {CHAN_WATCH_BENCH_CHANNEL_DESC_KIND, &editorial_channel_desc_entry},
    {CHAN_WATCH_BENCH_CHANNEL_SET_KIND, &editorial_channel_set_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *time_ptr = context;
    clockwake_need need = chan_watch_need(&bench_state.book, time_known ? *time_ptr : INT64_MIN);
    evtest_need result = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return result;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need,
    .context = &bench_time_us,
    .wake_selector = "channels.watch",
    .wake_offset = offsetof(chan_watch_book, wake_s),
    .tick_kind = CHANNELS_CLOCK_TICK,
    .wake_kind = CHANNELS_CLOCK_WAKE,
    .cross_kinds = NULL,
    .cross_count = 0,
};

void chan_watch_bench_switch(bool is_on, bool is_halted) {
    memset(&bench_sync_state, 0, sizeof bench_sync_state);
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        bench_sync_state.channels[index].switch_on = is_on ? 1u : 0u;
        bench_sync_state.channels[index].halted = is_halted ? 1u : 0u;
    }
}

static void bench_forget_event(void) {
    if (bench_content_state.pubs[0].used == 0) return;
    memset(&bench_content_state.pubs[0], 0, sizeof bench_content_state.pubs[0]);
    memset(&bench_content_state.posts[0], 0, sizeof bench_content_state.posts[0]);
    memset(&bench_content_state.events[0], 0, sizeof bench_content_state.events[0]);
}

bool chan_watch_bench_open(void) {
    evwire_report report;
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem, .foreign = &bench_foreign,
                            .shared = bench_shared, .shared_count = 1,
                            .module = "channels.watch", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = CHAN_WATCH_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = 32768, .inputs = bench_inputs, .input_count = 12,
                               .need = &bench_need_config};
    memset(&bench_state, 0, sizeof bench_state);
    bench_forget_event();
    memset(&bench_kit, 0, sizeof bench_kit);
    bench_time_us = (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S * CHAN_WATCH_BENCH_MICROS;
    bench_at_s = 0;
    bench_opened = evtest_kit_open(&bench_kit, &config, &extra, &report) == EVTEST_OK;
    chan_watch_bench_switch(true, false);
    return bench_opened;
}

const chan_watch_book *chan_watch_bench_book(void) {
    return &bench_state.book;
}

void chan_watch_bench_event_starts(uint32_t pub_num, int64_t start_utc) {
    bench_forget_event();
    bench_content_state.pubs[0].used = 1u;
    chan_watch_bench_make_id(bench_content_state.pubs[0].pub_id, pub_num);
    bench_content_state.pubs[0].post_id[0] = 0x51u;
    bench_content_state.posts[0].used = 1u;
    bench_content_state.posts[0].post_id[0] = 0x51u;
    bench_content_state.posts[0].event_id[0] = 0x52u;
    bench_content_state.events[0].used = 1u;
    bench_content_state.events[0].event_id[0] = 0x52u;
    bench_content_state.events[0].has_core = 1u;
    bench_content_state.events[0].start_utc = start_utc;
}

void chan_watch_bench_set_time_s(int64_t time_s) {
    bench_time_us = time_s * CHAN_WATCH_BENCH_MICROS;
}

void chan_watch_bench_set_unknown_time(void) {
    bench_time_us = INT64_MIN;
}

int64_t chan_watch_bench_time_s(void) {
    return bench_time_us == INT64_MIN ? 0 : bench_time_us / CHAN_WATCH_BENCH_MICROS;
}

bool chan_watch_bench_preset(const chan_watch_book *book) {
    return bench_opened && evtest_kit_preset(&bench_kit, "channels.watch", book, sizeof *book) == EVTEST_OK;
}

bool chan_watch_bench_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us, .stored = true};
    return bench_opened && evtest_kit_fold(&bench_kit, &event) == EVTEST_OK;
}

bool chan_watch_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us, .stored = true};
    return bench_opened && evtest_kit_step(&bench_kit, &event) == EVTEST_OK;
}

bool chan_watch_bench_start(uint64_t starts) {
    return bench_opened && evtest_kit_start(&bench_kit, starts, bench_time_us) == EVTEST_OK;
}

evtest_idle chan_watch_bench_idle(void) {
    evtest_idle_clock clock = {.time_us = bench_time_us, .tick_kind = CHANNELS_CLOCK_TICK,
                               .wake_kind = CHANNELS_CLOCK_WAKE};
    return evtest_kit_idle(&bench_kit, &clock);
}

bool chan_watch_bench_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed, .at_s = bench_at_s, .asked_s = 0, .reserved = 0};
    bench_at_s += 1u + missed;
    if (bench_time_us != INT64_MIN) bench_time_us += (int64_t)(1u + missed) * CHAN_WATCH_BENCH_MICROS;
    return chan_watch_bench_step(CHANNELS_CLOCK_TICK, &tick, sizeof tick);
}

void chan_watch_bench_make_id(uint8_t out_id[CHANNELS_ID_BYTES], uint32_t number) {
    memset(out_id, 0, CHANNELS_ID_BYTES);
    memcpy(out_id, &number, sizeof number);
}

bool chan_watch_bench_add_channel(uint8_t channel, uint8_t service, uint8_t mode, uint8_t outcome_class) {
    editorial_channel_desc desc;
    unsigned char buf[sizeof desc + 4];
    memset(&desc, 0, sizeof desc);
    desc.channel = channel;
    desc.mode = mode;
    desc.outcome_class = outcome_class;
    desc.service = service;
    desc.enabled = 1;
    desc.lang_count = 1;
    desc.langs[0] = 'e';
    desc.langs[1] = 'n';
    desc.name_bytes = 4;
    memcpy(buf, &desc, sizeof desc);
    memcpy(buf + sizeof desc, "chan", 4);
    return chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_DESC_KIND, buf, sizeof buf);
}

bool chan_watch_bench_set_config(uint32_t first_delay_s, uint32_t repeat_s, uint16_t watch_days) {
    channels_watch_config cfg = {
        .person = 7, .first_delay_s = first_delay_s, .repeat_s = repeat_s, .watch_days = watch_days};
    return chan_watch_bench_step(CHANNELS_WATCH_CONFIG, &cfg, sizeof cfg);
}

bool chan_watch_bench_set_until(uint32_t pub_num, uint8_t channel, int64_t until_utc) {
    channels_watch_until_set event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.until_utc = until_utc;
    event.channel = channel;
    return chan_watch_bench_step(CHANNELS_WATCH_UNTIL_SET, &event, sizeof event);
}

bool chan_watch_bench_pub_due(uint32_t pub_num, uint32_t post_num, uint32_t revision, uint8_t channel) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    chan_watch_bench_make_id(due.pub_id, pub_num);
    chan_watch_bench_make_id(due.post_id, post_num);
    due.due_utc = chan_watch_bench_time_s();
    due.revision = revision;
    due.channel = channel;
    due.mode = EDITORIAL_MODE_API;
    return chan_watch_bench_step(CHAN_WATCH_BENCH_PUB_DUE_KIND, &due, sizeof due);
}

bool chan_watch_bench_pub_live(uint32_t pub_num, uint8_t channel, int64_t live_utc, const char *remote_id) {
    editorial_pub_live live;
    unsigned char buf[sizeof live + CHANNELS_REMOTE_ID_MAX];
    size_t id_len = remote_id != NULL ? strlen(remote_id) : 0;
    uint16_t id_bytes = 0;
    uint32_t fixed = sizeof live;
    uint32_t total = 0;
    if (id_len > CHANNELS_REMOTE_ID_MAX) id_len = CHANNELS_REMOTE_ID_MAX;
    memcpy(&id_bytes, &id_len, sizeof id_bytes);
    total = fixed + id_bytes;
    memset(&live, 0, sizeof live);
    chan_watch_bench_make_id(live.pub_id, pub_num);
    live.live_utc = live_utc;
    live.remote_id_bytes = id_bytes;
    live.channel = channel;
    live.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    memcpy(buf, &live, sizeof live);
    if (id_bytes > 0) memcpy(buf + sizeof live, remote_id, id_bytes);
    return chan_watch_bench_step(CHAN_WATCH_BENCH_PUB_LIVE_KIND, buf, total);
}

bool chan_watch_bench_pub_failed(uint32_t pub_num, uint8_t channel) {
    editorial_pub_failed failed;
    memset(&failed, 0, sizeof failed);
    chan_watch_bench_make_id(failed.pub_id, pub_num);
    failed.channel = channel;
    failed.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    return chan_watch_bench_step(CHAN_WATCH_BENCH_PUB_FAILED_KIND, &failed, sizeof failed);
}

bool chan_watch_bench_post_withdrawn(uint32_t post_num, uint32_t revision) {
    editorial_post_withdrawn withdrawn;
    memset(&withdrawn, 0, sizeof withdrawn);
    chan_watch_bench_make_id(withdrawn.post_id, post_num);
    withdrawn.revision = revision;
    withdrawn.reason = EDITORIAL_WITHDRAW_PERSON;
    withdrawn.actor = EDITORIAL_ORIGIN_PERSON;
    return chan_watch_bench_step(CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND, &withdrawn, sizeof withdrawn);
}

bool chan_watch_bench_reactor_start(uint32_t pub_num, uint32_t call, uint8_t channel, uint8_t service) {
    channels_started started;
    memset(&started, 0, sizeof started);
    chan_watch_bench_make_id(started.pub_id, pub_num);
    started.call = call;
    started.operation = CHANNELS_OP_SEND;
    started.attempt = 1;
    started.channel = channel;
    started.service = service;
    return chan_watch_bench_step(CHANNELS_STARTED, &started, sizeof started);
}

bool chan_watch_bench_reactor_end(uint32_t pub_num, uint32_t call, uint8_t channel) {
    channels_ended ended;
    memset(&ended, 0, sizeof ended);
    chan_watch_bench_make_id(ended.pub_id, pub_num);
    ended.call = call;
    ended.operation = CHANNELS_OP_SEND;
    ended.attempt = 1;
    ended.channel = channel;
    ended.result = CHANNELS_RESULT_LIVE;
    return chan_watch_bench_step(CHANNELS_ENDED, &ended, sizeof ended);
}

outcall_done chan_watch_bench_make_done(uint32_t call, uint8_t service, uint8_t outcome, uint8_t verdict) {
    outcall_done done;
    channels_done_arg arg;
    memset(&done, 0, sizeof done);
    memset(&arg, 0, sizeof arg);
    done.call = call;
    done.service = service;
    done.operation = CHANNELS_OP_CHECK;
    done.outcome = outcome;
    done.attempts = 1;
    arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    arg.check_verdict = verdict;
    memcpy(done.done_arg, &arg, sizeof arg);
    return done;
}

bool chan_watch_bench_answer(const outcall_done *done) {
    return chan_watch_bench_step(CHANNELS_OUTCALL_DONE, done, sizeof *done);
}

uint32_t chan_watch_bench_out_count(void) {
    return evtest_output_count(&bench_kit.bench);
}

bool chan_watch_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&bench_kit.bench, index, head, payload);
}

uint32_t chan_watch_bench_count_kind(uint16_t kind) {
    uint32_t total = evtest_output_count(&bench_kit.bench);
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload;
    for (uint32_t index = 0; index < total; index++) {
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found += 1;
    }
    return found;
}

bool chan_watch_bench_find_output(uint16_t kind, uint32_t nth, void *out, uint32_t len) {
    chan_watch_tail_buf buf = {.fixed = out, .fixed_len = len, .tail = NULL, .tail_cap = 0};
    return chan_watch_bench_find_output_tail(kind, nth, &buf);
}

static void copy_tail_out(const ev_head *head, const unsigned char *payload, const chan_watch_tail_buf *buf) {
    uint32_t avail;
    uint32_t copy;
    if (buf->tail == NULL || buf->tail_cap == 0) return;
    avail = head->len - buf->fixed_len;
    copy = avail < buf->tail_cap ? avail : buf->tail_cap;
    memset(buf->tail, 0, buf->tail_cap);
    if (copy > 0) memcpy(buf->tail, payload + buf->fixed_len, copy);
}

bool chan_watch_bench_find_output_tail(uint16_t kind, uint32_t nth, const chan_watch_tail_buf *buf) {
    uint32_t total = evtest_output_count(&bench_kit.bench);
    uint32_t seen = 0;
    ev_head head;
    const unsigned char *payload;
    for (uint32_t index = 0; index < total; index++) {
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != kind) continue;
        if (seen != nth) { seen += 1; continue; }
        if (head.len < buf->fixed_len) return false;
        memcpy(buf->fixed, payload, buf->fixed_len);
        copy_tail_out(&head, payload, buf);
        return true;
    }
    return false;
}

void chan_watch_audit_snapshot(chan_watch_book *out) {
    memcpy(out, &bench_state.book, sizeof *out);
}

bool chan_watch_audit_unchanged(const chan_watch_book *before) {
    return memcmp(before, &bench_state.book, sizeof *before) == 0;
}

bool chan_watch_audit_no_outputs(void) {
    return chan_watch_bench_out_count() == 0;
}

static const uint16_t chan_watch_audit_sizes_kinds[15] = {
    CHANNELS_WATCH_CONFIG,
    CHANNELS_WATCH_STARTED,
    CHANNELS_CONFIRMED,
    CHANNELS_GONE,
    CHANNELS_REJECTED_AFTER,
    CHANNELS_WATCH_UNTIL_SET,
    CHANNELS_ALERT,
    CHANNELS_STARTED,
    CHANNELS_ENDED,
    CHAN_WATCH_BENCH_PUB_LIVE_KIND,
    CHAN_WATCH_BENCH_PUB_FAILED_KIND,
    CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND,
    CHAN_WATCH_BENCH_PUB_DUE_KIND,
    CHAN_WATCH_BENCH_CHANNEL_DESC_KIND,
    CHAN_WATCH_BENCH_CHANNEL_SET_KIND,
};

static const uint32_t chan_watch_audit_sizes_bytes[15] = {
    sizeof(channels_watch_config),
    sizeof(channels_watch_started),
    sizeof(channels_confirmed),
    sizeof(channels_gone),
    sizeof(channels_rejected_after),
    sizeof(channels_watch_until_set),
    sizeof(channels_alert),
    sizeof(channels_started),
    sizeof(channels_ended),
    sizeof(editorial_pub_live),
    sizeof(editorial_pub_failed),
    sizeof(editorial_post_withdrawn),
    sizeof(editorial_pub_due),
    sizeof(editorial_channel_desc),
    sizeof(editorial_channel_set),
};

static uint32_t chan_watch_audit_fixed_size(uint16_t kind) {
    for (uint32_t index = 0; index < 15; index++) {
        if (chan_watch_audit_sizes_kinds[index] == kind) return chan_watch_audit_sizes_bytes[index];
    }
    return 0;
}

bool chan_watch_audit_fold_event(uint16_t kind, const void *fixed, const void *tail, uint32_t tail_len) {
    static unsigned char buffer[1024];
    uint32_t fixed_len = chan_watch_audit_fixed_size(kind);
    if (fixed_len == 0 || fixed_len > sizeof buffer || tail_len > sizeof buffer - fixed_len) return false;
    memset(buffer, 0, sizeof buffer);
    if (fixed != NULL) memcpy(buffer, fixed, fixed_len);
    if (tail_len > 0 && tail != NULL) memcpy(buffer + fixed_len, tail, tail_len);
    return chan_watch_bench_fold(kind, buffer, fixed_len + tail_len);
}
