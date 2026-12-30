#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { SWEEP_AGAIN_MS = 3600000 };

static uint32_t fate_of(const mserve *driver, const unsigned char *hash) {
    const mserve_fate *fate = &driver->config.fate;
    return fate->look == NULL ? MSERVE_FATE_USED : fate->look(fate->context, hash);
}

static bool job_holds(const mserve_job *job, const unsigned char *hash) {
    for (uint32_t part = 0; part < job->finish.stored; part++) {
        if (memcmp(job->stored.parts[part], hash, UPLOAD_HASH_BYTES) == 0) return true;
    }
    return false;
}

static bool held(const mserve *driver, const unsigned char *hash) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        mbook_stage stage = driver->uploads.rows[row].stage;
        bool keeping = stage == MBOOK_STAGE_STORING || stage == MBOOK_STAGE_TELLING || stage == MBOOK_STAGE_WAITING;
        if (keeping && job_holds(&driver->jobs[row], hash)) return true;
    }
    return false;
}

static bool erased(const void *context, const unsigned char *hash) {
    const mserve *driver = context;
    return fate_of(driver, hash) == MSERVE_FATE_ERASED && !held(driver, hash);
}

static void store_one(mserve *driver, uint32_t row) {
    mserve_job *job = &driver->jobs[row];
    media_store *store = driver->config.media;
    media_outcome outcome = job->begun ? media_finish_step(store, &job->finish, &job->stored)
                                       : media_finish_begin(store, &job->finish, &job->stored);
    job->begun = true;
    if (outcome != MEDIA_OK || media_finish_ended(&job->finish)) mserve_upload_kept(driver, row, outcome);
}

static void sweep_parts(mserve *driver) {
    uint32_t open[MBOOK_UPLOADS];
    uint32_t count = 0;
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        const mbook_upload *upload = &driver->uploads.rows[row];
        open[count] = upload->upload;
        count += upload->upload != 0 && upload->stage != MBOOK_STAGE_CLEARING ? 1u : 0u;
    }
    (void)media_sweep(driver->config.media, open, count);
}

static void forget(mserve *driver, uint32_t row) {
    mbook_upload_free(&driver->uploads, row);
    sweep_parts(driver);
}

static uint32_t clearing_due(const mserve *driver, uint64_t now) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (driver->uploads.rows[row].stage == MBOOK_STAGE_CLEARING && now >= driver->jobs[row].again_ms) return row;
    }
    return MBOOK_NONE;
}

mserve_left mserve_let_go(mserve *driver, const unsigned char *hash) {
    if (fate_of(driver, hash) == MSERVE_FATE_USED) return MSERVE_NOTHING_LEFT;
    if (held(driver, hash)) return MSERVE_LEFT_HELD;
    return media_drop(driver->config.media, hash) == MEDIA_OK ? MSERVE_NOTHING_LEFT : MSERVE_LEFT_ON_DISK;
}

static bool cleared_one(mserve *driver, const mserve_job *job) {
    const unsigned char *hash = job->stored.parts[job->cleared];
    const bool added = (job->stored.added >> job->cleared & 1u) != 0;
    const mserve_left left = added ? mserve_let_go(driver, hash) : MSERVE_NOTHING_LEFT;
    return left == MSERVE_NOTHING_LEFT || mserve_owe(driver, hash, left);
}

static void clear_on(mserve *driver, uint32_t row, uint64_t now) {
    mserve_job *job = &driver->jobs[row];
    if (job->cleared >= job->finish.stored) {
        forget(driver, row);
        return;
    }
    if (cleared_one(driver, job)) {
        job->cleared++;
        job->again_ms = 0;
        return;
    }
    job->again_ms = mserve_later(now, MSERVE_AGAIN_MS);
    sweep_parts(driver);
}

static uint32_t missed_by_now(const mserve *driver) {
    return driver->reap.missed > driver->missed ? driver->reap.missed : driver->missed;
}

void mserve_sweep_begin(mserve *driver) {
    if (!driver->config.media->ready) return;
    driver->missed = missed_by_now(driver);
    driver->reap_again_ms = 0;
    media_reap_begin(&driver->reap);
}

static void sweep_on(mserve *driver, uint64_t now) {
    const media_index index = {.context = driver, .known = erased};
    media_outcome outcome;
    if (driver->reap_again_ms != 0 && now >= driver->reap_again_ms) mserve_sweep_begin(driver);
    if (!driver->reap.running) return;
    outcome = media_reap_step(driver->config.media, &driver->reap, &index);
    if (driver->reap.running) return;
    driver->missed = outcome == MEDIA_OK ? driver->reap.missed : missed_by_now(driver);
    if (driver->missed > 0 || outcome != MEDIA_OK) driver->reap_again_ms = mserve_later(now, SWEEP_AGAIN_MS);
}

uint32_t mserve_owed(const mserve *driver) {
    uint32_t files = missed_by_now(driver) + mserve_owed_files(driver);
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        bool waits = driver->uploads.rows[row].stage == MBOOK_STAGE_CLEARING && driver->jobs[row].again_ms != 0;
        files += waits ? 1u : 0u;
    }
    return files;
}

static void end_stale(mserve *driver) {
    uint32_t row = mbook_upload_stale(&driver->uploads, mserve_now(driver));
    mbook_stage stage;
    if (row == MBOOK_NONE) return;
    stage = driver->uploads.rows[row].stage;
    if (stage == MBOOK_STAGE_ASKED || stage == MBOOK_STAGE_WAITING) {
        forget(driver, row);
    } else {
        mserve_upload_tell(driver, row, UPLOAD_PUT_CUT);
    }
}

bool mserve_storing(const mserve *driver) {
    if (driver->reap.running || mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING) != MBOOK_NONE) return true;
    return mserve_owed_due(driver, mserve_now(driver)) || clearing_due(driver, mserve_now(driver)) != MBOOK_NONE;
}

void mserve_store_turn(mserve *driver) {
    const uint64_t now = mserve_now(driver);
    uint32_t storing = mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING);
    uint32_t clearing = clearing_due(driver, now);
    end_stale(driver);
    if (storing != MBOOK_NONE) store_one(driver, storing);
    if (clearing != MBOOK_NONE) clear_on(driver, clearing, now);
    mserve_owed_on(driver, now);
    sweep_on(driver, now);
}

void mserve_store_restart(mserve *driver) {
    memset(&driver->uploads, 0, sizeof driver->uploads);
    (void)media_sweep(driver->config.media, NULL, 0);
    if (driver->config.fate.look != NULL) mserve_sweep_begin(driver);
}
