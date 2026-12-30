#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { CLEAR_AGAIN_MS = 60000, SWEEP_AGAIN_MS = 3600000 };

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

static void forget(mserve *driver, uint32_t row) {
    uint32_t open[MBOOK_UPLOADS];
    uint32_t count = 0;
    mbook_upload_free(&driver->uploads, row);
    for (uint32_t other = 0; other < MBOOK_UPLOADS; other++) {
        open[count] = driver->uploads.rows[other].upload;
        count += open[count] != 0 ? 1u : 0u;
    }
    (void)media_sweep(driver->config.media, open, count);
}

static uint32_t clearing_due(const mserve *driver, uint64_t now) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (driver->uploads.rows[row].stage == MBOOK_STAGE_CLEARING && now >= driver->jobs[row].again_ms) return row;
    }
    return MBOOK_NONE;
}

static bool stays(mserve *driver, const mserve_job *job, uint64_t file) {
    const unsigned char *hash = job->stored.parts[job->cleared];
    if ((job->stored.added & file) == 0 || fate_of(driver, hash) == MSERVE_FATE_USED) return false;
    if (held(driver, hash)) return (job->owed & file) != 0;
    return media_drop(driver->config.media, hash) != MEDIA_OK;
}

static void clear_one(mserve *driver, uint32_t row) {
    mserve_job *job = &driver->jobs[row];
    const uint64_t file = (uint64_t)1 << job->cleared;
    job->owed = stays(driver, job, file) ? job->owed | file : job->owed & ~file;
    job->cleared++;
}

static void clear_on(mserve *driver, uint32_t row, uint64_t now) {
    mserve_job *job = &driver->jobs[row];
    if (job->cleared < job->finish.stored) {
        clear_one(driver, row);
        return;
    }
    if (job->owed == 0) {
        forget(driver, row);
        return;
    }
    job->stored.added = job->owed;
    job->cleared = 0;
    job->again_ms = mserve_later(now, CLEAR_AGAIN_MS);
}

static uint32_t missed_by_now(const mserve *driver) {
    return driver->reap.missed > driver->missed ? driver->reap.missed : driver->missed;
}

void mserve_sweep_begin(mserve *driver) {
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
    driver->missed = driver->reap.missed + (outcome == MEDIA_OK ? 0u : 1u);
    if (driver->missed > 0) driver->reap_again_ms = mserve_later(now, SWEEP_AGAIN_MS);
}

uint32_t mserve_owed(const mserve *driver) {
    uint32_t files = missed_by_now(driver);
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (driver->uploads.rows[row].stage != MBOOK_STAGE_CLEARING) continue;
        for (uint64_t left = driver->jobs[row].owed; left != 0; left &= left - 1u) files++;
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
    return clearing_due(driver, mserve_now(driver)) != MBOOK_NONE;
}

void mserve_store_turn(mserve *driver) {
    const uint64_t now = mserve_now(driver);
    uint32_t storing = mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING);
    uint32_t clearing = clearing_due(driver, now);
    end_stale(driver);
    if (storing != MBOOK_NONE) store_one(driver, storing);
    if (clearing != MBOOK_NONE) clear_on(driver, clearing, now);
    sweep_on(driver, now);
}

void mserve_store_restart(mserve *driver) {
    memset(&driver->uploads, 0, sizeof driver->uploads);
    (void)media_sweep(driver->config.media, NULL, 0);
    if (driver->config.fate.look != NULL) mserve_sweep_begin(driver);
}
