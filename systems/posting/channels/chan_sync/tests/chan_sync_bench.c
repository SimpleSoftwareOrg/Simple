#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 4194304, BENCH_MICROS = 1000000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[CHAN_SYNC_SCRATCH_BYTES];
static chan_sync_state bench_state;
static evtest_kit kit;
static bool opened;
static int64_t bench_time_us = (int64_t)BENCH_BASE_TIME_S * BENCH_MICROS;
static uint32_t bench_at_s;

static const ev_entry *const bench_foreign_entries[] = {
    &editorial_pub_due_entry,
    &editorial_channel_desc_entry,
    &editorial_channel_set_entry,
    &editorial_pub_follow_op_entry,
    &editorial_missed_limit_set_entry,
    &editorial_pub_follow_alert_entry,
    &editorial_channel_account_entry,
};

static const ev_catalog bench_foreign = {
    .name = "posting.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = 7,
};

static const ev_bind bench_binds[] = {
    {.slot = 0, .kind = BENCH_PUB_DUE_KIND},
    {.slot = 1, .kind = BENCH_CHANNEL_DESC_KIND},
    {.slot = 2, .kind = BENCH_CHANNEL_SET_KIND},
    {.slot = 3, .kind = BENCH_PUB_FOLLOW_KIND},
    {.slot = 4, .kind = BENCH_MISSED_LIMIT_KIND},
    {.slot = 5, .kind = BENCH_FOLLOW_ALERT_KIND},
    {.slot = 6, .kind = BENCH_ACCOUNT_KIND},
};

static posting_content_state bench_content_state;
static posting_book_pub kept_pubs[POSTING_BOOK_PUBS];

static const ev_selector bench_content_selectors[] = {
    {.name = "posting.content", .offset = 0, .bytes = sizeof(posting_content_state), .folds = NULL, .fold_count = 0},
};

static const ev_module bench_content_module = {
    .name = "posting.content", .selectors = bench_content_selectors, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state),
};

static const ev_instance bench_instances[] = {
    {.module = &chan_sync_module, .state = &bench_state, .state_bytes = sizeof bench_state,
     .binds = bench_binds, .bind_count = 7},
};

static const ev_instance bench_shared[] = {
    {.module = &bench_content_module, .state = &bench_content_state, .state_bytes = sizeof bench_content_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "channels",
    .catalog = &channels_catalog,
    .instances = bench_instances,
    .instance_count = 1,
};

static const ev_kind_ref bench_inputs[] = {
    {CHANNELS_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_OUTCALL_GO, &outcall_go_entry},
    {CHANNELS_OUTCALL_ANSWERED, &outcall_answered_entry},
    {CHANNELS_OUTCALL_DONE, &outcall_done_entry},
    {CHANNELS_SWITCH_SET, &channels_switch_set_entry},
    {CHANNELS_STORE_SEEN, &channels_store_seen_entry},
    {BENCH_PUB_DUE_KIND, &editorial_pub_due_entry},
    {BENCH_CHANNEL_DESC_KIND, &editorial_channel_desc_entry},
    {BENCH_ACCOUNT_KIND, &editorial_channel_account_entry},
    {BENCH_CHANNEL_SET_KIND, &editorial_channel_set_entry},
    {BENCH_PUB_FOLLOW_KIND, &editorial_pub_follow_op_entry},
    {BENCH_MISSED_LIMIT_KIND, &editorial_missed_limit_set_entry},
    {BENCH_FOLLOW_ALERT_KIND, &editorial_pub_follow_alert_entry},
};

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *time_ptr = context;
    clockwake_need need = chan_sync_need(&bench_state.book, time_known ? *time_ptr : INT64_MIN);
    evtest_need result = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return result;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need,
    .context = &bench_time_us,
    .wake_selector = "channels.sync",
    .wake_offset = offsetof(chan_sync_book, wake_s),
    .tick_kind = CHANNELS_CLOCK_TICK,
    .wake_kind = CHANNELS_CLOCK_WAKE,
    .cross_kinds = NULL,
    .cross_count = 0,
};

bool chan_sync_bench_open(void) {
    evwire_report report;
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem, .foreign = &bench_foreign,
                            .shared = bench_shared, .shared_count = 1,
                            .module = "channels.sync", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = 16384, .inputs = bench_inputs, .input_count = 12,
                               .need = &bench_need_config};
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_content_state, 0, sizeof bench_content_state);
    memset(&kit, 0, sizeof kit);
    bench_time_us = (int64_t)BENCH_BASE_TIME_S * BENCH_MICROS;
    bench_at_s = 0;
    opened = evtest_kit_open(&kit, &config, &extra, &report) == EVTEST_OK;
    return opened;
}

void bench_event_starts(const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t start_utc) {
    memset(&bench_content_state, 0, sizeof bench_content_state);
    bench_content_state.pubs[0].used = 1u;
    memcpy(bench_content_state.pubs[0].pub_id, pub_id, CHANNELS_ID_BYTES);
    bench_content_state.pubs[0].post_id[0] = 0x51u;
    bench_content_state.posts[0].used = 1u;
    bench_content_state.posts[0].post_id[0] = 0x51u;
    bench_content_state.posts[0].event_id[0] = 0x52u;
    bench_content_state.events[0].used = 1u;
    bench_content_state.events[0].event_id[0] = 0x52u;
    bench_content_state.events[0].has_core = 1u;
    bench_content_state.events[0].start_utc = start_utc;
}

const chan_sync_book *chan_sync_bench_book(void) {
    return &bench_state.book;
}

void bench_set_time_s(int64_t time_s) {
    bench_time_us = time_s * BENCH_MICROS;
}

void bench_set_unknown_time(void) {
    bench_time_us = INT64_MIN;
}

bool chan_sync_bench_preset(const chan_sync_book *book) {
    return opened && evtest_kit_preset(&kit, "channels.sync", book, sizeof *book) == EVTEST_OK;
}

bool chan_sync_bench_refold(void) {
    bool folded;
    memcpy(kept_pubs, bench_content_state.pubs, sizeof kept_pubs);
    folded = opened && evtest_kit_refold(&kit) == EVTEST_OK;
    memcpy(bench_content_state.pubs, kept_pubs, sizeof kept_pubs);
    return folded;
}

bool chan_sync_bench_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us, .stored = true};
    return opened && evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool chan_sync_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us, .stored = true};
    return opened && evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool bench_leaves(uint8_t channel) {
    const chan_sync_item *item = chan_sync_in_flight(&bench_state.book, channel);
    outcall_go event = {.starts = 1, .budget_ms = CHAN_SYNC_BUDGET_MS, .attempt = 1};
    if (item == NULL) return false;
    event.call = item->call;
    event.operation = item->operation;
    event.service = bench_state.book.channels[channel - 1u].service;
    return chan_sync_bench_step(CHANNELS_OUTCALL_GO, &event, sizeof event);
}

bool chan_sync_bench_start(uint64_t starts) {
    bool started;
    memcpy(kept_pubs, bench_content_state.pubs, sizeof kept_pubs);
    started = opened && evtest_kit_start(&kit, starts, bench_time_us) == EVTEST_OK;
    memcpy(bench_content_state.pubs, kept_pubs, sizeof kept_pubs);
    return started;
}

bool bench_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed, .at_s = bench_at_s, .asked_s = 0, .reserved = 0};
    bench_at_s += 1u + missed;
    if (bench_time_us != INT64_MIN) bench_time_us += (int64_t)(1u + missed) * BENCH_MICROS;
    return chan_sync_bench_step(CHANNELS_CLOCK_TICK, &tick, sizeof tick);
}

bool bench_tick_or_idle(uint32_t missed) {
    return bench_tick(missed) || evtest_kit_need_fault(&kit) == EVTEST_NEED_TICK_IDLE;
}

void bench_make_id(uint8_t out_id[CHANNELS_ID_BYTES], uint32_t number) {
    memset(out_id, 0, CHANNELS_ID_BYTES);
    memcpy(out_id, &number, sizeof number);
}

bool bench_add_tokenless_channel(uint8_t channel, uint8_t service, uint8_t outcome_class, uint16_t flags) {
    editorial_channel_desc desc;
    unsigned char buf[sizeof desc + 4];
    memset(&desc, 0, sizeof desc);
    desc.channel = channel;
    desc.mode = EDITORIAL_MODE_API;
    desc.outcome_class = outcome_class;
    desc.service = service;
    desc.enabled = 1;
    desc.lang_count = 1;
    desc.langs[0] = 'e';
    desc.langs[1] = 'n';
    desc.name_bytes = 4;
    desc.flags = flags;
    memcpy(buf, &desc, sizeof desc);
    memcpy(buf + sizeof desc, "test", 4);
    return chan_sync_bench_step(BENCH_CHANNEL_DESC_KIND, buf, sizeof buf);
}

static bool bench_hold_token(uint8_t channel, uint8_t service) {
    channels_started started = {.operation = CHANNELS_OP_TOKEN_REFRESH, .attempt = 1, .channel = channel, .service = service};
    channels_ended ended = {.operation = CHANNELS_OP_TOKEN_REFRESH, .attempt = 1, .channel = channel,
                            .result = CHANNELS_RESULT_REFRESHED, .wait_s = 3600};
    int64_t now_us = bench_time_us;
    bool folded;
    bench_time_us = now_us - (int64_t)BENCH_TOKEN_AGE_S * BENCH_MICROS;
    folded = chan_sync_bench_fold(CHANNELS_STARTED, &started, sizeof started);
    folded = chan_sync_bench_fold(CHANNELS_ENDED, &ended, sizeof ended) && folded;
    bench_time_us = now_us;
    return folded;
}

bool bench_add_channel(uint8_t channel, uint8_t service, uint8_t outcome_class, uint16_t flags) {
    if (!bench_add_tokenless_channel(channel, service, outcome_class, flags)) return false;
    return service != CHANNELS_SERVICE_BUSINESS || bench_hold_token(channel, service);
}

bool bench_add_mode_channel(uint8_t channel, uint8_t mode, uint8_t outcome_class) {
    editorial_channel_desc desc;
    unsigned char buf[sizeof desc + 4];
    memset(&desc, 0, sizeof desc);
    desc.channel = channel;
    desc.mode = mode;
    desc.outcome_class = outcome_class;
    desc.service = 0;
    desc.enabled = 1;
    desc.lang_count = 1;
    desc.langs[0] = 'e';
    desc.langs[1] = 'n';
    desc.name_bytes = 4;
    memcpy(buf, &desc, sizeof desc);
    memcpy(buf + sizeof desc, "non1", 4);
    return chan_sync_bench_step(BENCH_CHANNEL_DESC_KIND, buf, sizeof buf);
}

bool bench_store_seen(uint8_t state) {
    const channels_store_seen event = {.at_utc = 1, .state = state};
    return chan_sync_bench_step(CHANNELS_STORE_SEEN, &event, sizeof event);
}

bool bench_set_switch(uint8_t channel, uint8_t enabled) {
    channels_switch_set toggle = {.person = 42, .channel = channel, .enabled = enabled};
    return chan_sync_bench_step(CHANNELS_SWITCH_SET, &toggle, sizeof toggle);
}

bool bench_set_channel_enabled(uint8_t channel, uint8_t enabled) {
    editorial_channel_set set;
    unsigned char buf[sizeof set + 4];
    memset(&set, 0, sizeof set);
    set.channel = channel;
    set.mode = EDITORIAL_MODE_API;
    set.enabled = enabled;
    set.lang_count = 1;
    set.name_bytes = 4;
    memcpy(buf, &set, sizeof set);
    memcpy(buf + sizeof set, "chan", 4);
    return chan_sync_bench_step(BENCH_CHANNEL_SET_KIND, buf, sizeof buf);
}

bool bench_set_gap(uint8_t channel, uint32_t min_gap_s) {
    editorial_channel_desc desc = {.channel = channel, .mode = EDITORIAL_MODE_API, .service = channel, .enabled = 1,
                                   .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .lang_count = 1, .name_bytes = 4,
                                   .langs = {'e', 'n'}, .flags = 3, .min_gap_s = min_gap_s};
    unsigned char buf[sizeof desc + 4];
    memcpy(buf, &desc, sizeof desc);
    memcpy(buf + sizeof desc, "test", 4);
    return chan_sync_bench_step(BENCH_CHANNEL_DESC_KIND, buf, sizeof buf);
}

bool bench_set_missed_limit(uint32_t limit_s) {
    editorial_missed_limit_set event = {.limit_s = limit_s};
    bench_content_state.last_look.missed_limit_s = limit_s;
    return chan_sync_bench_step(BENCH_MISSED_LIMIT_KIND, &event, sizeof event);
}

posting_last_look_book *bench_last_look(void) {
    return &bench_content_state.last_look;
}

static posting_book_pub *bench_row_for(uint32_t pub_num) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    bench_make_id(pub_id, pub_num);
    return &bench_content_state.pubs[posting_book_place_pub(bench_content_state.pubs, pub_id) % POSTING_BOOK_PUBS];
}

static void bench_fill_message(posting_book_pub *row, uint32_t pub_num, uint32_t post_num, uint8_t channel) {
    memset(row, 0, sizeof *row);
    bench_make_id(row->pub_id, pub_num);
    bench_make_id(row->post_id, post_num);
    row->due_utc = BENCH_BASE_TIME_S;
    row->revision = pub_num;
    row->channel = channel;
    row->mode = POSTING_BOOK_MODE_API;
    row->state = POSTING_BOOK_PUB_DUE;
    row->used = 1;
}

posting_book_pub *bench_hold_message(uint32_t pub_num, uint32_t post_num, uint8_t channel) {
    posting_book_pub *row = bench_row_for(pub_num);
    bench_fill_message(row, pub_num, post_num, channel);
    return row;
}

bool bench_queue_pub(uint32_t pub_num, uint8_t channel, uint8_t mode) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    bench_make_id(due.pub_id, pub_num);
    bench_make_id(due.post_id, pub_num + 1000);
    due.due_utc = BENCH_BASE_TIME_S;
    due.revision = 1;
    due.attempt = 0;
    due.channel = channel;
    due.mode = mode;
    if (posting_book_find_pub(bench_content_state.pubs, due.pub_id) >= POSTING_BOOK_PUBS) {
        bench_fill_message(bench_row_for(pub_num), pub_num, pub_num + 1000, channel);
    }
    return chan_sync_bench_step(BENCH_PUB_DUE_KIND, &due, sizeof due);
}

outcall_done bench_make_done(uint32_t call, uint8_t service, uint16_t operation, uint8_t outcome) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = call;
    done.service = service;
    done.operation = operation;
    done.outcome = outcome;
    done.attempts = 1;
    return done;
}

outcall_done bench_done_with_arg(const outcall_done *base, const channels_done_arg *arg) {
    outcall_done done = *base;
    memcpy(done.done_arg, arg, sizeof *arg);
    return done;
}

bool bench_answer(const outcall_done *done) {
    return chan_sync_bench_step(CHANNELS_OUTCALL_DONE, done, sizeof *done);
}

uint32_t chan_sync_bench_out_count(void) {
    return evtest_output_count(&kit.bench);
}

uint32_t chan_sync_bench_wakes(void) {
    return evtest_wake_count(&kit.bench);
}

uint32_t bench_count_kind(uint16_t kind) {
    uint32_t total = evtest_output_count(&kit.bench);
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload;
    for (uint32_t index = 0; index < total; index++) {
        if (evtest_output(&kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool bench_find_output(uint16_t kind, uint32_t nth, void *out, uint32_t len) {
    bench_tail_buf buf = {.fixed = out, .fixed_len = len, .tail = NULL, .tail_cap = 0};
    return bench_find_output_tail(kind, nth, &buf);
}

static void copy_tail_out(const ev_head *head, const unsigned char *payload, const bench_tail_buf *buf) {
    uint32_t avail;
    uint32_t copy;
    if (buf->tail == NULL || buf->tail_cap == 0) return;
    avail = head->len - buf->fixed_len;
    copy = avail < buf->tail_cap ? avail : buf->tail_cap;
    memset(buf->tail, 0, buf->tail_cap);
    if (copy > 0) memcpy(buf->tail, payload + buf->fixed_len, copy);
}

bool bench_find_output_tail(uint16_t kind, uint32_t nth, const bench_tail_buf *buf) {
    uint32_t total = evtest_output_count(&kit.bench);
    uint32_t seen = 0;
    ev_head head;
    const unsigned char *payload;
    for (uint32_t index = 0; index < total; index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind) continue;
        if (seen != nth) { seen += 1; continue; }
        if (head.len < buf->fixed_len) return false;
        memcpy(buf->fixed, payload, buf->fixed_len);
        copy_tail_out(&head, payload, buf);
        return true;
    }
    return false;
}
