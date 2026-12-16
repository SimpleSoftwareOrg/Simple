#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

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

static void clear_one(mserve *driver, uint32_t row) {
    mserve_job *job = &driver->jobs[row];
    const unsigned char *hash;
    bool added;
    if (job->cleared >= job->finish.stored) {
        forget(driver, row);
        return;
    }
    added = (job->stored.added >> job->cleared & 1u) != 0;
    hash = job->stored.parts[job->cleared];
    job->cleared++;
    if (added && fate_of(driver, hash) != MSERVE_FATE_USED && !held(driver, hash)) (void)media_drop(driver->config.media, hash);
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
    return mbook_upload_at(&driver->uploads, MBOOK_STAGE_CLEARING) != MBOOK_NONE;
}

void mserve_store_turn(mserve *driver) {
    const media_index index = {.context = driver, .known = erased};
    uint32_t storing = mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING);
    uint32_t clearing = mbook_upload_at(&driver->uploads, MBOOK_STAGE_CLEARING);
    end_stale(driver);
    if (storing != MBOOK_NONE) store_one(driver, storing);
    if (clearing != MBOOK_NONE) clear_one(driver, clearing);
    if (driver->reap.running) (void)media_reap_step(driver->config.media, &driver->reap, &index);
}

void mserve_store_restart(mserve *driver) {
    memset(&driver->uploads, 0, sizeof driver->uploads);
    (void)media_sweep(driver->config.media, NULL, 0);
    if (driver->config.fate.look != NULL) media_reap_begin(&driver->reap);
}
