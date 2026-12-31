#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_fuzz_model.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"

enum {
    MODEL_MAX_GROUPS = 256,
    MODEL_MAX_RECORDS = 1024,
    FUZZ_STEPS = 64,
    FUZZ_STAGED_BYTES = 1024
};

typedef struct model_group {
    evfollow_place place;
    uint32_t first_record;
    uint32_t record_count;
} model_group;

typedef struct model_state {
    model_group groups[MODEL_MAX_GROUPS];
    uint32_t group_count;
    uint64_t seqs[MODEL_MAX_RECORDS];
    uint32_t record_count;
    uint32_t settled;
    uint64_t replaced;
    bool torn;
} model_state;

typedef struct reader_log {
    uint64_t seqs[MODEL_MAX_RECORDS];
    uint32_t count;
} reader_log;

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t where;
} fuzz_cursor;

static rawfile g_writer;
static rawfile_guard g_guard;
static evfollow g_reader;
static model_state g_model;
static reader_log g_log;
static _Alignas(8) unsigned char g_staged[FUZZ_STAGED_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_cursor *cursor) {
    if (cursor->where >= cursor->size) return 0;
    return cursor->data[cursor->where++];
}

static bool record_seq(void *context, const rawfile_record *record) {
    reader_log *log = context;
    if (log->count < MODEL_MAX_RECORDS) log->seqs[log->count] = record->head.seq;
    log->count++;
    return true;
}

static uint64_t synced_base(void) {
    if (g_model.group_count == 0) return RAWFILE_HEADER_BYTES;
    return g_model.groups[g_model.group_count - 1u].place.offset;
}

static void append_model_group(uint32_t bytes, uint64_t first_seq, uint32_t count) {
    evfollow_place place = {synced_base() + bytes, g_model.group_count + 1u,
                            evfollow_kit_group_crc(evfollow_kit_group(), bytes)};
    model_group *slot = &g_model.groups[g_model.group_count];
    uint32_t index;
    slot->place = place;
    slot->first_record = g_model.record_count;
    slot->record_count = count;
    for (index = 0; index < count; index++) g_model.seqs[g_model.record_count + index] = first_seq + index;
    g_model.record_count += count;
    g_model.settled = g_model.group_count;
    g_model.group_count++;
}

static void prepare_commit_writer(uint64_t base) {
    if (g_model.torn) {
        require(evfollow_kit_truncate(base));
        g_model.torn = false;
    }
    if (!rawfile_is_open(&g_writer)) require(evfollow_kit_open_writer(&g_writer, &g_guard));
}

static void step_commit(fuzz_cursor *cursor) {
    uint32_t count = 1u + (next_byte(cursor) % 4u);
    uint32_t length = (next_byte(cursor) % 40u) * 2u;
    uint32_t index;
    uint32_t used = 0;
    uint64_t first_seq = g_model.record_count + 1u + g_model.replaced * MODEL_MAX_RECORDS;
    if (g_model.group_count >= MODEL_MAX_GROUPS || g_model.record_count + count > MODEL_MAX_RECORDS) return;
    prepare_commit_writer(synced_base());
    for (index = 0; index < count; index++) {
        uint32_t made = evfollow_kit_put_event(evfollow_kit_group() + used, EVFOLLOW_KIT_BUFFER_BYTES - used,
                                               first_seq + index, length);
        require(made > 0);
        used += made;
    }
    require(rawfile_commit(&g_writer, evfollow_kit_group(), used, EVFOLLOW_KIT_BUFFER_BYTES) == RAWFILE_OK);
    append_model_group(used + RAWFILE_COMMIT_BYTES, first_seq, count);
}

static void step_tear(fuzz_cursor *cursor) {
    evfollow_kit_commit commit = {0, 1, g_model.group_count + 1u, 0};
    uint32_t length = next_byte(cursor);
    uint32_t made;
    if (g_model.torn) return;
    made = evfollow_kit_put_event(g_staged, sizeof g_staged, 9000, 16);
    if (!evfollow_kit_file_value(&commit.value)) return;
    commit.group_bytes = made;
    require(evfollow_kit_put_commit(g_staged + made, &commit));
    length = length % (made + RAWFILE_COMMIT_BYTES);
    if (length == 0) length = 1;
    require(evfollow_kit_append_raw(g_staged, length));
    g_model.torn = true;
    g_model.settled = g_model.group_count;
}

static bool same_place(const evfollow_place *first, const evfollow_place *second) {
    return first->offset == second->offset && first->group == second->group && first->crc == second->crc;
}

static bool place_in_model(const evfollow_place *place) {
    if (place->group == 0) return place->offset == RAWFILE_HEADER_BYTES && place->crc == 0;
    if (place->group > g_model.group_count) return false;
    return same_place(&g_model.groups[place->group - 1u].place, place);
}

static uint32_t model_end_for_group(uint64_t group) {
    const model_group *slot;
    if (group == 0) return 0;
    slot = &g_model.groups[group - 1u];
    return slot->first_record + slot->record_count;
}

static void step_cut_back(fuzz_cursor *cursor) {
    bool same_again = (next_byte(cursor) & 1u) != 0;
    if (g_model.torn) {
        require(evfollow_kit_truncate(synced_base()));
        g_model.torn = false;
        return;
    }
    if (g_model.group_count == g_model.settled) return;
    g_model.group_count--;
    g_model.record_count = g_model.groups[g_model.group_count].first_record;
    if (!same_again) g_model.replaced++;
    require(evfollow_kit_truncate(synced_base()));
    rawfile_close(&g_writer);
}

static const evfollow_place *pick_stop(fuzz_cursor *cursor, uint64_t reader_offset) {
    uint32_t pick;
    if (g_model.group_count == 0 || (next_byte(cursor) % 4u) != 0) return NULL;
    pick = next_byte(cursor) % g_model.group_count;
    if (g_model.groups[pick].place.offset < reader_offset) return NULL;
    return &g_model.groups[pick].place;
}

static void check_log(uint64_t group) {
    uint32_t index;
    require(g_log.count == model_end_for_group(group));
    for (index = 0; index < g_log.count; index++) require(g_log.seqs[index] == g_model.seqs[index]);
}

static const evfollow_visit_ops fuzz_visit_ops = {.call = record_seq};

static void step_poll(fuzz_cursor *cursor) {
    evfollow_visit visit = {&fuzz_visit_ops, &g_log};
    evfollow_place before = evfollow_at(&g_reader);
    uint64_t groups = 0;
    const evfollow_place *stop = pick_stop(cursor, before.offset);
    evfollow_rc result = evfollow_read(&g_reader, stop, visit, &groups);
    if (!place_in_model(&before)) {
        require(result == EVFOLLOW_TAKEN_BACK && groups == 0);
        require(evfollow_kit_open_reader(&g_reader, NULL));
        g_log.count = 0;
        return;
    }
    require(result == (stop == NULL ? EVFOLLOW_NONE : EVFOLLOW_STOPPED));
    require(evfollow_at(&g_reader).group == (stop == NULL ? g_model.group_count : stop->group));
    check_log(evfollow_at(&g_reader).group);
}

bool evfollow_fuzz_run(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {data, size, 0};
    uint32_t step;
    memset(&g_model, 0, sizeof g_model);
    memset(&g_log, 0, sizeof g_log);
    require(evfollow_kit_start(1));
    require(evfollow_kit_open_writer(&g_writer, &g_guard));
    require(evfollow_kit_open_reader(&g_reader, NULL));
    for (step = 0; step < FUZZ_STEPS; step++) {
        uint8_t action = next_byte(&cursor) % 4u;
        if (action == 0) step_commit(&cursor);
        else if (action == 1) step_tear(&cursor);
        else if (action == 2) step_cut_back(&cursor);
        else step_poll(&cursor);
    }
    return true;
}
