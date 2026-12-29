#include "systems/posting/channels/chan_sync/stories/tests/story_stage.h"

#include <string.h>

#include "lib/rt/evstep/evstep.h"
#include "lib/rt/rawfile/rawfile.h"

enum { STAGE_AREA_BYTES = 65536, STAGE_KIT_BYTES = 65536, STAGE_STEP_BYTES = 16384, STAGE_JOURNAL_BYTES = 2097152 };

typedef struct stage_entry {
    ev_head head;
} stage_entry;

enum { STAGE_ENTRY_BYTES = sizeof(stage_entry) };

static _Alignas(8) unsigned char stage_area[STAGE_AREA_BYTES];
static _Alignas(8) unsigned char stage_kit_area[STAGE_AREA_BYTES];
static _Alignas(8) unsigned char stage_kit_journal[STAGE_KIT_BYTES];
static _Alignas(8) unsigned char stage_scratch[CHAN_SYNC_SCRATCH_BYTES];
static _Alignas(8) unsigned char stage_journal[STAGE_JOURNAL_BYTES];
static uint32_t stage_journal_used;
static uint32_t stage_out_from;
static uint32_t stage_out_until;
static uint64_t stage_next_seq;
static chan_sync_state stage_state;
static chan_sync_state stage_kept;
static posting_content_state stage_content;
static evtest_kit stage_kit;
static bool stage_built;

static const ev_entry *const stage_foreign_entries[] = {
    &editorial_pub_due_entry,          &editorial_channel_desc_entry,     &editorial_channel_set_entry,
    &editorial_pub_follow_op_entry,    &editorial_missed_limit_set_entry, &editorial_pub_follow_alert_entry,
    &editorial_channel_account_entry,
};

static const ev_catalog stage_foreign = {
    .name = "posting.foreign", .scope = EV_SCOPE_FOREIGN, .entries = stage_foreign_entries, .entry_count = 7};

static const ev_bind stage_binds[] = {
    {.slot = 0, .kind = BENCH_PUB_DUE_KIND},      {.slot = 1, .kind = BENCH_CHANNEL_DESC_KIND},
    {.slot = 2, .kind = BENCH_CHANNEL_SET_KIND},  {.slot = 3, .kind = BENCH_PUB_FOLLOW_KIND},
    {.slot = 4, .kind = BENCH_MISSED_LIMIT_KIND}, {.slot = 5, .kind = BENCH_FOLLOW_ALERT_KIND},
    {.slot = 6, .kind = BENCH_ACCOUNT_KIND},
};

static const ev_selector stage_content_selectors[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_module stage_content_module = {
    .name = "posting.content", .selectors = stage_content_selectors, .selector_count = 1, .state_bytes = sizeof(posting_content_state)};

static const ev_instance stage_instances[] = {
    {.module = &chan_sync_module, .state = &stage_state, .state_bytes = sizeof stage_state, .binds = stage_binds, .bind_count = 7}};

static const ev_instance stage_shared[] = {
    {.module = &stage_content_module, .state = &stage_content, .state_bytes = sizeof stage_content}};

static const ev_subsystem stage_subsystem = {
    .name = "channels", .catalog = &channels_catalog, .instances = stage_instances, .instance_count = 1};

static const ev_kind_ref stage_inputs[] = {
    {CHANNELS_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_OUTCALL_GO, &outcall_go_entry},
    {CHANNELS_OUTCALL_DONE, &outcall_done_entry},
    {CHANNELS_SWITCH_SET, &channels_switch_set_entry},
    {CHANNELS_STORE_SEEN, &channels_store_seen_entry},
    {BENCH_PUB_DUE_KIND, &editorial_pub_due_entry},
    {BENCH_CHANNEL_DESC_KIND, &editorial_channel_desc_entry},
    {BENCH_CHANNEL_SET_KIND, &editorial_channel_set_entry},
    {BENCH_PUB_FOLLOW_KIND, &editorial_pub_follow_op_entry},
    {BENCH_FOLLOW_ALERT_KIND, &editorial_pub_follow_alert_entry},
};

static bool stage_build(void) {
    evwire_report report;
    const evtest_config config = {.system_name = "posting", .subsystem = &stage_subsystem, .foreign = &stage_foreign,
                                  .shared = stage_shared, .shared_count = 1, .module = "channels.sync",
                                  .area = stage_kit_area, .area_bytes = sizeof stage_kit_area, .scratch = stage_scratch,
                                  .scratch_bytes = sizeof stage_scratch, .system_number = BENCH_SYSTEM};
    const evtest_kit_config extra = {.journal = stage_kit_journal, .journal_bytes = sizeof stage_kit_journal,
                                     .step_bytes = STAGE_STEP_BYTES, .inputs = stage_inputs,
                                     .input_count = sizeof stage_inputs / sizeof stage_inputs[0]};
    return evtest_kit_open(&stage_kit, &config, &extra, &report) == EVTEST_OK;
}

bool story_stage_open(void) {
    if (!stage_built) stage_built = stage_build();
    memset(&stage_state, 0, sizeof stage_state);
    memset(stage_content.pubs, 0, sizeof stage_content.pubs);
    memset(stage_content.channels, 0, sizeof stage_content.channels);
    memset(&stage_content.last_look, 0, sizeof stage_content.last_look);
    stage_journal_used = 0;
    stage_next_seq = 1;
    return stage_built;
}

static uint32_t round_up(uint32_t bytes) {
    return (bytes + 7u) / 8u * 8u;
}

static bool keep(const ev_head *head, const unsigned char *payload) {
    const stage_entry entry = {.head = *head};
    const uint32_t bytes = STAGE_ENTRY_BYTES + round_up(head->len);
    if (sizeof stage_journal - stage_journal_used < bytes) return false;
    memcpy(stage_journal + stage_journal_used, &entry, sizeof entry);
    if (head->len > 0) memcpy(stage_journal + stage_journal_used + sizeof entry, payload, head->len);
    stage_journal_used += bytes;
    return true;
}

static bool keep_records(uint32_t bytes) {
    uint32_t offset = 0;
    while (offset < bytes) {
        rawfile_record record;
        ev_head head;
        if (!rawfile_parse(stage_area + offset, bytes - offset, offset, &record)) return false;
        head = evstep_head_of(&record);
        if (!keep(&head, record.payload)) return false;
        if (offset == 0) stage_out_from = record.size;
        offset += record.size;
    }
    stage_out_until = bytes;
    return true;
}

bool story_stage_next(story_output *output) {
    rawfile_record record;
    ev_head head;
    if (stage_out_from >= stage_out_until) return false;
    if (!rawfile_parse(stage_area + stage_out_from, stage_out_until - stage_out_from, stage_out_from, &record)) return false;
    head = evstep_head_of(&record);
    *output = (story_output){.payload = record.payload, .bytes = head.len, .kind = head.kind};
    stage_out_from += record.size;
    return true;
}

bool story_stage_step(const story_event *event) {
    const evstep_engine engine = {.plan = &stage_kit.bench.plan, .scratch = stage_scratch, .scratch_bytes = sizeof stage_scratch};
    const evstep_input input = {.stored = true, .payload = event->payload,
                                .head = {.len = event->bytes, .kind = event->kind, .seq = stage_next_seq, .time_us = event->time_us}};
    evstep_area area = {.bytes = stage_area, .cap = sizeof stage_area};
    evstep_result result = {0};
    stage_out_from = 0;
    stage_out_until = 0;
    if (evstep_run(&engine, &input, &area, &result) != EVSTEP_DONE) return false;
    stage_next_seq = result.next_seq;
    return keep_records(result.bytes);
}

static void fold_journal(void) {
    uint32_t offset = 0;
    while (offset < stage_journal_used) {
        stage_entry entry;
        memcpy(&entry, stage_journal + offset, sizeof entry);
        offset += STAGE_ENTRY_BYTES;
        evstep_fold(&stage_kit.bench.plan, 0, &entry.head, stage_journal + offset);
        offset += round_up(entry.head.len);
    }
}

bool story_stage_refolds(void) {
    memcpy(&stage_kept, &stage_state, sizeof stage_kept);
    memset(&stage_state, 0, sizeof stage_state);
    fold_journal();
    return memcmp(&stage_kept, &stage_state, sizeof stage_kept) == 0;
}

const chan_sync_book *story_stage_book(void) {
    return &stage_state.book;
}

posting_content_state *story_stage_content(void) {
    return &stage_content;
}
