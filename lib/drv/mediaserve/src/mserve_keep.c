#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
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
    media_outcome outcome;
    if (!job->begun || job->finish.stored < job->finish.count) {
        if (driver->list_failed) return;
        mserve_sure(driver);
        if (driver->list_failed) {
            mserve_upload_kept(driver, row, MEDIA_DISK);
            return;
        }
    }
    outcome = job->begun ? media_finish_step(store, &job->finish, &job->stored)
                         : media_finish_begin(store, &job->finish, &job->stored);
    job->begun = true;
    if (outcome != MEDIA_OK || media_finish_ended(&job->finish)) mserve_upload_kept(driver, row, outcome);
}

static bool elapsed(uint64_t now, uint64_t start_ms, uint64_t span) {
    return now >= start_ms && now - start_ms >= span;
}

void mserve_owed_arm(mserve *driver, uint64_t now) {
    if (driver->owed_armed && now >= driver->owed_at_ms) return;
    driver->owed_at_ms = now;
    driver->owed_armed = true;
}

bool mserve_owed_due(const mserve *driver, uint64_t now) {
    return driver->owed_armed && elapsed(now, driver->owed_at_ms, MSERVE_AGAIN_MS);
}

static bool reap_due(const mserve *driver, uint64_t now) {
    uint64_t span = driver->reap_soon ? MSERVE_AGAIN_MS : SWEEP_AGAIN_MS;
    if (!driver->config.media->ready) return false;
    return driver->reap_retry && !driver->reap.running && elapsed(now, driver->reap_at_ms, span);
}

void mserve_sure(mserve *driver) {
    if (driver->list_failed) return;
    if (media_sure(driver->config.media) != MEDIA_OK) {
        driver->config.media->uncounted = true;
        driver->list_failed = true;
    }
}

static void sweep_parts(mserve *driver) {
    uint32_t open[MBOOK_UPLOADS];
    uint32_t count = 0;
    if (driver->list_failed) return;
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        const mbook_upload *upload = &driver->uploads.rows[row];
        open[count] = upload->upload;
        count += upload->upload != 0 && upload->stage != MBOOK_STAGE_CLEARING ? 1u : 0u;
    }
    if (media_sweep(driver->config.media, open, count) != MEDIA_OK) {
        driver->config.media->uncounted = true;
        driver->list_failed = true;
    }
}

static void forget(mserve *driver, uint32_t row) {
    media_release(driver->config.media, driver->uploads.rows[row].upload);
    mbook_upload_free(&driver->uploads, row);
    memset(&driver->jobs[row], 0, sizeof driver->jobs[row]);
    sweep_parts(driver);
}

static uint32_t clearing_row(const mserve *driver, bool waiting) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        bool waits = driver->jobs[row].wait != MSERVE_NOTHING_LEFT;
        if (driver->uploads.rows[row].stage == MBOOK_STAGE_CLEARING && waits == waiting) return row;
    }
    return MBOOK_NONE;
}

mserve_left mserve_let_go(mserve *driver, const unsigned char *hash) {
    const uint32_t fate = fate_of(driver, hash);
    if (fate == MSERVE_FATE_USED) return MSERVE_NOTHING_LEFT;
    if (fate != MSERVE_FATE_ERASED && fate != MSERVE_FATE_UNKNOWN) return MSERVE_LEFT_ON_DISK;
    if (held(driver, hash)) return MSERVE_LEFT_HELD;
    return media_erase(driver->config.media, hash) == MEDIA_OK ? MSERVE_NOTHING_LEFT : MSERVE_LEFT_ON_DISK;
}

static bool clear_step(mserve *driver, uint32_t row, uint64_t now, bool solo) {
    mserve_job *job = &driver->jobs[row];
    if (job->cleared >= job->finish.stored) {
        forget(driver, row);
        return false;
    }
    bool added = (job->stored.added >> job->cleared & 1u) != 0;
    mserve_left left = added ? mserve_let_go(driver, job->stored.parts[job->cleared]) : MSERVE_NOTHING_LEFT;
    bool touched = added && (left == MSERVE_NOTHING_LEFT || left == MSERVE_LEFT_ON_DISK);
    if (left == MSERVE_NOTHING_LEFT || mserve_owe(driver, job->stored.parts[job->cleared], left)) {
        job->cleared++;
        job->wait = MSERVE_NOTHING_LEFT;
        return touched;
    }
    job->wait = core_at_most_u8(left, MSERVE_LEFT_ON_DISK);
    mserve_owed_arm(driver, now);
    if (solo) sweep_parts(driver);
    return touched;
}

static uint32_t missed_by_now(const mserve *driver) {
    return driver->reap.missed > driver->missed ? driver->reap.missed : driver->missed;
}

static void defer_reap(mserve *driver, uint64_t now) {
    driver->missed = missed_by_now(driver);
    driver->reap.running = false;
    driver->reap_retry = true;
    driver->reap_soon = true;
    driver->reap_at_ms = now;
}

void mserve_sweep_begin(mserve *driver) {
    if (!driver->config.media->ready) return;
    driver->missed = missed_by_now(driver);
    driver->reap_retry = false;
    driver->reap_soon = false;
    media_reap_begin(&driver->reap);
}

static void sweep_on(mserve *driver, uint64_t now) {
    const media_index index = {.context = driver, .known = erased};
    media_outcome outcome;
    if (!driver->reap.running) return;
    if (driver->list_failed) {
        defer_reap(driver, now);
        return;
    }
    outcome = media_reap_step(driver->config.media, &driver->reap, &index);
    if (outcome == MEDIA_DISK) driver->list_failed = true;
    if (driver->reap.running) return;
    driver->missed = outcome == MEDIA_OK ? driver->reap.missed : missed_by_now(driver);
    driver->reap_retry = driver->missed > 0 || outcome != MEDIA_OK || driver->config.media->used.files > 0;
    driver->reap_soon = false;
    if (driver->reap_retry) driver->reap_at_ms = now;
}

uint32_t mserve_owed(const mserve *driver) {
    uint32_t files = missed_by_now(driver) + mserve_owed_files(driver);
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        files += driver->uploads.rows[row].stage == MBOOK_STAGE_CLEARING && driver->jobs[row].wait == MSERVE_LEFT_ON_DISK ? 1u : 0u;
    }
    return files;
}

static bool retry_clearing(mserve *driver, uint64_t now) {
    bool touched = false;
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        if (driver->uploads.rows[row].stage != MBOOK_STAGE_CLEARING || driver->jobs[row].wait == MSERVE_NOTHING_LEFT) continue;
        driver->jobs[row].wait = MSERVE_NOTHING_LEFT;
        touched = clear_step(driver, row, now, false) || touched;
    }
    return touched;
}

static void retry_owed(mserve *driver, uint64_t now) {
    bool touched = driver->owed_count > 0;
    driver->owed_at_ms = now;
    driver->owed_armed = false;
    if (touched) mserve_owed_pass(driver);
    touched = retry_clearing(driver, now) || touched;
    if (touched) mserve_sure(driver);
    if (driver->owed_count > 0 || clearing_row(driver, true) != MBOOK_NONE) {
        driver->owed_at_ms = now;
        driver->owed_armed = true;
    }
}

static void end_stale(mserve *driver, uint64_t now) {
    uint32_t row = mbook_upload_stale(&driver->uploads, now);
    mbook_stage stage;
    if (row == MBOOK_NONE) return;
    stage = driver->uploads.rows[row].stage;
    if (stage == MBOOK_STAGE_ASKED || stage == MBOOK_STAGE_WAITING) {
        forget(driver, row);
    } else {
        mserve_upload_tell(driver, row, UPLOAD_PUT_CUT);
    }
}

static void clamp_timers(mserve *driver, uint64_t now) {
    if (driver->owed_armed && now < driver->owed_at_ms) driver->owed_at_ms = now;
    if (driver->reap_retry && now < driver->reap_at_ms) driver->reap_at_ms = now;
    mbook_uploads_clamp(&driver->uploads, now);
}

bool mserve_storing(const mserve *driver) {
    uint64_t now = mserve_now(driver);
    if (driver->reap.running || mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING) != MBOOK_NONE) return true;
    return mserve_owed_due(driver, now) || reap_due(driver, now) || clearing_row(driver, false) != MBOOK_NONE;
}

static void run_reap(mserve *driver, uint64_t now) {
    if (driver->list_failed) {
        defer_reap(driver, now);
    } else {
        mserve_sweep_begin(driver);
    }
}

void mserve_store_turn(mserve *driver) {
    const uint64_t now = mserve_now(driver);
    uint32_t storing = mbook_upload_at(&driver->uploads, MBOOK_STAGE_STORING);
    uint32_t clearing;
    clamp_timers(driver, now);
    end_stale(driver, now);
    if (storing != MBOOK_NONE) store_one(driver, storing);
    if (mserve_owed_due(driver, now)) retry_owed(driver, now);
    if (reap_due(driver, now)) run_reap(driver, now);
    clearing = clearing_row(driver, false);
    if (clearing != MBOOK_NONE && clear_step(driver, clearing, now, true)) mserve_sure(driver);
    sweep_on(driver, now);
}

void mserve_tidy_begin(mserve *driver) {
    sweep_parts(driver);
    if (driver->config.fate.look != NULL) mserve_sweep_begin(driver);
}

void mserve_store_restart(mserve *driver) {
    for (uint32_t row = 0; row < MBOOK_UPLOADS; row++) {
        mbook_upload *upload = &driver->uploads.rows[row];
        bool stored = upload->stage == MBOOK_STAGE_STORING || upload->stage == MBOOK_STAGE_TELLING ||
                      upload->stage == MBOOK_STAGE_WAITING || upload->stage == MBOOK_STAGE_CLEARING;
        if (stored) {
            upload->stage = MBOOK_STAGE_CLEARING;
            upload->upload = 0;
            upload->conn = 0;
        } else {
            mbook_upload_free(&driver->uploads, row);
            memset(&driver->jobs[row], 0, sizeof driver->jobs[row]);
        }
    }
    driver->tidy_due = true;
}
