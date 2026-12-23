#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

_Static_assert(DISK_LABEL_UNKNOWN == RUN_DISK_LABEL_UNKNOWN, "unknown label matches");
_Static_assert(DISK_LABEL_GARBAGE == RUN_DISK_LABEL_GARBAGE, "garbage label matches");
_Static_assert(DISK_LABEL_REBUILD == RUN_DISK_LABEL_REBUILD, "rebuild label matches");
_Static_assert(DISK_LABEL_KEEP == RUN_DISK_LABEL_KEEP, "keep label matches");

static const uint64_t RUN_DISK_DAY_US = UINT64_C(86400000000);
static const char run_disk_mirror_head[] = "mirror.";
static const char run_disk_mirror_name[] = "mirror";
static const char run_disk_gate_head[] = "gate-mirror.";
static const char run_disk_gate_name[] = "gate-mirror";

static uint8_t place_of_root(uint8_t root) {
    if (root == RUN_DISK_ROOT_WORK) return DISK_PLACE_WORK;
    if (root == RUN_DISK_ROOT_RUNS) return DISK_PLACE_RUNS;
    if (root == RUN_DISK_ROOT_CACHES) return DISK_PLACE_CACHES;
    return DISK_PLACE_OTHER;
}

static bool phase_at_work(uint8_t phase) {
    if (phase == RUN_PHASE_PREPARING || phase == RUN_PHASE_RUNNING || phase == RUN_PHASE_HARVESTING) {
        return true;
    }
    return phase == RUN_PHASE_PUBLISHING || phase == RUN_PHASE_DISCARDING;
}

static uint8_t stage_of_phase(uint8_t phase) {
    if (phase_at_work(phase)) return DISK_STAGE_AT_WORK;
    if (phase == RUN_PHASE_READY) return DISK_STAGE_READY;
    if (phase == RUN_PHASE_PUBLISHED) return DISK_STAGE_PUBLISHED;
    if (phase == RUN_PHASE_FAILED) return DISK_STAGE_FAILED;
    if (phase == RUN_PHASE_DISCARDED) return DISK_STAGE_DISCARDED;
    return DISK_STAGE_NONE;
}

static bool any_run_preparing(const run_ledger_book *ledger) {
    uint32_t count = ledger->used < RUN_LEDGER_ROWS ? ledger->used : RUN_LEDGER_ROWS;
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (ledger->rows[idx].phase == RUN_PHASE_PREPARING) return true;
    }
    return false;
}

static bool mirror_target(core_str_t name, core_str_t *target) {
    if (core_str_starts_with(name, core_str_from_cstr(run_disk_mirror_head))) {
        *target = core_str_from_cstr(run_disk_mirror_name);
        return true;
    }
    if (core_str_starts_with(name, core_str_from_cstr(run_disk_gate_head))) {
        *target = core_str_from_cstr(run_disk_gate_name);
        return true;
    }
    return false;
}

static bool row_is_fresh_whole(const disk_book_row *entry, int64_t now_us) {
    if (entry->read_us <= 0 || entry->state != RUN_DISK_STATE_WHOLE) return false;
    if (now_us < entry->read_us) return false;
    return (uint64_t)now_us - (uint64_t)entry->read_us < RUN_DISK_DAY_US;
}

static bool row_is_mirror_named(const disk_book_row *entry, uint64_t self_num, core_str_t target) {
    if (!entry->used || entry->number == self_num || entry->root != RUN_DISK_ROOT_WORK) return false;
    if (entry->hidden != 0u || entry->name_bytes != target.len) return false;
    return memcmp(entry->name, target.ptr, target.len) == 0;
}

static bool mirror_whole_now(const disk_book *book, uint64_t self_num, core_str_t name, int64_t now_us) {
    core_str_t target = {0};
    if (!mirror_target(name, &target)) return false;
    for (uint32_t idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        const disk_book_row *entry = &book->rows[idx];
        if (row_is_mirror_named(entry, self_num, target) && row_is_fresh_whole(entry, now_us)) return true;
    }
    return false;
}

static const disk_run *fill_disk_run(const run_ledger_book *ledger, uint64_t run_id, disk_run *info) {
    const run_ledger_row *entry;
    if (run_id == 0u) return NULL;
    entry = run_ledger_find(ledger, run_id);
    if (entry == NULL) return NULL;
    *info = (disk_run){.run_id = entry->run_id, .asked_us = entry->asked_us, .pull = entry->pull,
                       .pull_state = entry->pull_state, .stage = stage_of_phase(entry->phase)};
    return info;
}

static disk_facts build_label_facts(const run_disk_scratch *scratch, const disk_book_row *row,
                                    int64_t now_us, const run_disk_size *record) {
    const diskline *line = &scratch->line;
    core_str_t name = {.ptr = (const char *)line->name, .len = line->name_len};
    return (disk_facts){
        .name = name,
        .bytes = record->bytes,
        .rebuild_bytes = record->rebuild_bytes,
        .newest_us = record->newest_us,
        .now_us = now_us,
        .place = place_of_root(record->root),
        .whole = record->state == RUN_DISK_STATE_WHOLE,
        .changed = disk_book_changed(row, record->bytes, record->newest_us) != 0u,
        .mirror_whole = mirror_whole_now(&scratch->state.book, record->number, name, now_us),
        .run_preparing = any_run_preparing(scratch->ledger),
    };
}

void run_disk_label(const run_disk_scratch *scratch, const disk_book_row *row, int64_t now_us, run_disk_size *record) {
    disk_facts facts = build_label_facts(scratch, row, now_us, record);
    disk_run info = {0};
    const disk_run *run = fill_disk_run(scratch->ledger, disk_rules_run(&facts), &info);
    disk_verdict verdict = disk_rules_judge(&facts, run);
    record->run_id = verdict.run_id;
    record->label = verdict.label;
    record->reason = verdict.reason;
}
