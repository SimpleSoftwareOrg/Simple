#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/fleetsim/tests/fleetkit_app.h"
#include "lib/sim/fleetsim/tests/fleetsweep_ledger.h"

enum { LOG_BYTES = 262144 };

static fleetsweep_ask *ask_of(fleetsweep_world *world, uint64_t number) {
    for (uint32_t index = 0; index < world->ask_count; index++) {
        if (world->asks[index].number == number) return &world->asks[index];
    }
    return NULL;
}

static void see_wanted(fleetsweep_world *world, uint64_t number, const nodework_job_wanted *wanted) {
    const uint32_t index = wanted->spec_digest[0];
    fleetsweep_ask *ask = &world->asks[index < world->ask_count ? index : 0];
    if (ask->number != 0 && ask->number != number) fleetsweep_break(world, FLEETSWEEP_ONE_RESULT, number);
    ask->number = number;
    ask->known = true;
    ask->stored++;
}

static bool is_same_end(const attemptfile_end *end, const nodework_ended *stored) {
    return end->cause == stored->cause && end->code == stored->code && end->cpu_ms == stored->cpu_ms &&
           end->peak_kib == stored->peak_kib && memcmp(end->result_digest, stored->result_digest, sizeof end->result_digest) == 0;
}

static void see_ended(fleetsweep_world *world, const nodework_ended *ended) {
    fleetsweep_try *row = fleetsweep_try_of(world, ended->key.seq);
    fleetsweep_ask *ask = ask_of(world, ended->job);
    const bool same = row->kept && is_same_end(&row->end, ended);
    row->stored = row->stored || same;
    if (ended->is_result == 0 || ask == NULL) return;
    ask->results++;
    ask->same_result = same && fleetsweep_is_result(&row->end) && ask == &world->asks[row->ask];
}

static bool see_record(void *context, const rawfile_record *record) {
    fleetsweep_world *world = context;
    nodework_job_wanted wanted;
    nodework_ended ended;
    nodework_job_dropped dropped;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->head.kind == FLEETKIT_JOB_WANTED) {
        memcpy(&wanted, record->payload, sizeof wanted);
        see_wanted(world, record->head.seq, &wanted);
    } else if (record->head.kind == FLEETKIT_ENDED) {
        memcpy(&ended, record->payload, sizeof ended);
        see_ended(world, &ended);
    } else if (record->head.kind == FLEETKIT_JOB_DROPPED) {
        memcpy(&dropped, record->payload, sizeof dropped);
        fleetsweep_ask *ask = ask_of(world, dropped.job);
        if (ask != NULL) ask->dropped++;
    }
    return true;
}

bool fleetsweep_log_walk(fleetsweep_world *world, rawfile_visit_fn visit, void *context) {
    static _Alignas(16) unsigned char buffer[LOG_BYTES];
    rawfile_guard guard = {0};
    rawfile file;
    rawfile_opened opened;
    const rawfile_open_args args = {.files = simfs_port(&world->fleet.machines[FLEETSIM_HEAD].disk), .name = core_str_from_cstr("events"),
                                    .guard = &guard, .read_only = true, .buffer = buffer, .buffer_bytes = sizeof buffer,
                                    .visit = visit, .context = context};
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return false;
    rawfile_close(&file);
    return true;
}

void fleetsweep_log_read(fleetsweep_world *world) {
    for (uint32_t index = 0; index < world->ask_count; index++) {
        fleetsweep_ask *ask = &world->asks[index];
        ask->stored = 0;
        ask->results = 0;
        ask->dropped = 0;
    }
    for (uint32_t index = 0; index < world->try_count; index++) world->tries[index].stored = false;
    if (!fleetsweep_log_walk(world, see_record, world)) fleetsweep_break(world, FLEETSWEEP_RUNS, 0);
}

bool fleetsweep_all_done(const fleetsweep_world *world) {
    bool done = true;
    for (uint32_t index = 0; index < world->ask_count; index++) done = done && (!world->asks[index].known || world->asks[index].done);
    return done;
}

static uint32_t tries_without_result(const fleetsweep_world *world, uint32_t ask) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < world->try_count; index++) {
        const fleetsweep_try *row = &world->tries[index];
        if (row->placed && row->ask == ask && !(row->kept && fleetsweep_is_result(&row->end))) count++;
    }
    return count;
}

static void check_job(fleetsweep_world *world, uint32_t index) {
    const fleetsweep_ask *ask = &world->asks[index];
    const bool one = ask->stored == 1u && ask->results == 1u && ask->dropped == 0 && ask->same_result;
    const bool given_up = ask->stored == 1u && ask->results == 0 && ask->dropped == 1u &&
                          tries_without_result(world, index) >= NODEBOOK_FAILURES_MOST;
    if (ask->number != 0 && !one && !given_up) fleetsweep_break(world, FLEETSWEEP_ONE_RESULT, ask->number);
    world->result->dropped += ask->dropped;
}

void fleetsweep_check_end(fleetsweep_world *world) {
    fleetsweep_ledger_settle(world);
    fleetsweep_log_read(world);
    for (uint32_t index = 0; index < world->ask_count; index++) check_job(world, index);
    for (uint32_t index = 0; index < world->try_count; index++) {
        const fleetsweep_try *row = &world->tries[index];
        if (!row->kept || row->stored) continue;
        if (fleetsweep_end_file(world, row) != PORTS_KFS_OK) fleetsweep_break(world, FLEETSWEEP_KEPT_END, row->seq);
    }
}
