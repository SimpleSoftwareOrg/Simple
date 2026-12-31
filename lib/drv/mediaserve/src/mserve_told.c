#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { STATUS_GO_ON = 202, REPLY_BYTES = 128 };

static const uint8_t OUTCOMES[] = {
    [MEDIA_OK] = UPLOAD_PUT_OK,     [MEDIA_REFUSED] = UPLOAD_PUT_REFUSED, [MEDIA_INCOMPLETE] = UPLOAD_PUT_INCOMPLETE,
    [MEDIA_NO_ROOM] = UPLOAD_PUT_NO_ROOM, [MEDIA_DISK] = UPLOAD_PUT_DISK, [MEDIA_FULL] = UPLOAD_PUT_FULL,
    [MEDIA_BUSY] = UPLOAD_PUT_BUSY};

static const uint8_t TYPES[] = {[MEDIA_TYPE_UNKNOWN] = UPLOAD_TYPE_UNKNOWN, [MEDIA_TYPE_JPEG] = UPLOAD_TYPE_JPEG,
                                [MEDIA_TYPE_PNG] = UPLOAD_TYPE_PNG,         [MEDIA_TYPE_WEBP] = UPLOAD_TYPE_WEBP,
                                [MEDIA_TYPE_MP4] = UPLOAD_TYPE_MP4,         [MEDIA_TYPE_WEBM] = UPLOAD_TYPE_WEBM,
                                [MEDIA_TYPE_MARKDOWN] = UPLOAD_TYPE_MARKDOWN, [MEDIA_TYPE_QUICKTIME] = UPLOAD_TYPE_QUICKTIME};

static void answer_open(mserve *driver, uint32_t index, const mbook_upload *row) {
    char storage[REPLY_BYTES];
    core_buf_t reply;
    CORE_BUF_START(&reply, storage);
    core_buf_put_str(&reply, core_str_from_cstr("{\"upload\":"));
    core_buf_put_u64(&reply, row->upload);
    core_buf_put_str(&reply, core_str_from_cstr(",\"parts\":"));
    core_buf_put_u64(&reply, row->parts);
    core_buf_put_str(&reply, core_str_from_cstr(",\"part_bytes\":"));
    core_buf_put_u64(&reply, UPLOAD_PART_BYTES);
    core_buf_put_char(&reply, '}');
    mserve_json(driver, index, &reply);
}

static void answer_item(mserve *driver, uint32_t index, uint32_t media) {
    char storage[REPLY_BYTES];
    core_buf_t reply;
    CORE_BUF_START(&reply, storage);
    core_buf_put_str(&reply, core_str_from_cstr("{\"media\":"));
    core_buf_put_u64(&reply, media);
    core_buf_put_char(&reply, '}');
    mserve_json(driver, index, &reply);
}

static void refuse(mserve *driver, uint64_t conn, uint16_t status) {
    uint32_t index = mserve_find(driver, conn);
    if (mserve_waits(driver, index)) mserve_said(driver, index, status);
}

void mserve_upload_tell(mserve *driver, uint32_t row, uint8_t outcome) {
    driver->jobs[row].outcome = outcome;
    driver->uploads.rows[row].stage = MBOOK_STAGE_TELLING;
    driver->uploads.rows[row].since_ms = mserve_now(driver);
}

void mserve_upload_kept(mserve *driver, uint32_t row, media_outcome outcome) {
    mserve_upload_tell(driver, row, OUTCOMES[outcome]);
}

static void on_opened(mserve *driver, uint32_t row, const upload_answer *record) {
    mbook_upload *upload = &driver->uploads.rows[row];
    uint32_t index = mserve_find(driver, record->conn);
    media_outcome admitted;
    if (record->status != MEDIA_STATUS_OK || !mbook_upload_named(&driver->uploads, row, record->upload)) {
        refuse(driver, record->conn, record->status == MEDIA_STATUS_OK ? MEDIA_STATUS_INTERNAL : record->status);
        mbook_upload_free(&driver->uploads, row);
        return;
    }
    memset(&driver->jobs[row], 0, sizeof driver->jobs[row]);
    upload->since_ms = mserve_now(driver);
    admitted = media_admit(driver->config.media, upload->upload, upload->bytes);
    if (admitted != MEDIA_OK) {
        mserve_upload_kept(driver, row, admitted);
    } else if (mserve_waits(driver, index)) {
        answer_open(driver, index, upload);
    } else {
        mserve_upload_tell(driver, row, UPLOAD_PUT_CUT);
    }
}

static void on_ending(mserve *driver, uint32_t row, const upload_answer *record) {
    mbook_upload *upload = &driver->uploads.rows[row];
    uint32_t index = mserve_find(driver, record->conn);
    uint64_t now = mserve_now(driver);
    if (record->status != STATUS_GO_ON) {
        refuse(driver, record->conn, record->status);
        upload->stage = MBOOK_STAGE_CLEARING;
        return;
    }
    driver->jobs[row].finish.upload = upload->upload;
    driver->jobs[row].finish.count = upload->parts;
    upload->stage = MBOOK_STAGE_STORING;
    if (mserve_waits(driver, index)) driver->slots[index].deadline_ms = mserve_later(now, MSERVE_STORE_MS);
}

static void on_recorded(mserve *driver, uint32_t row, const upload_answer *record) {
    uint32_t index = mserve_find(driver, record->conn);
    if (record->status != MEDIA_STATUS_OK || driver->jobs[row].outcome != UPLOAD_PUT_OK) {
        refuse(driver, record->conn, record->status == MEDIA_STATUS_OK ? MEDIA_STATUS_INTERNAL : record->status);
        driver->uploads.rows[row].stage = MBOOK_STAGE_CLEARING;
        return;
    }
    if (mserve_waits(driver, index)) answer_item(driver, index, record->media);
    mbook_upload_free(&driver->uploads, row);
}

void mserve_upload_answered(mserve *driver, uint32_t row, const upload_answer *record) {
    mbook_stage stage = driver->uploads.rows[row].stage;
    if (stage == MBOOK_STAGE_ASKED) on_opened(driver, row, record);
    if (stage == MBOOK_STAGE_ENDING) on_ending(driver, row, record);
    if (stage == MBOOK_STAGE_WAITING) on_recorded(driver, row, record);
}

void mserve_upload_untold(mserve *driver, uint32_t row) {
    mserve_job *job = &driver->jobs[row];
    job->tells++;
    if (job->tells < MSERVE_TELLS) {
        driver->uploads.rows[row].stage = MBOOK_STAGE_TELLING;
        return;
    }
    refuse(driver, driver->uploads.rows[row].conn, MEDIA_STATUS_INTERNAL);
    driver->uploads.rows[row].stage = MBOOK_STAGE_CLEARING;
}

uint32_t mserve_told_write(mserve *driver, uint32_t row) {
    const mbook_upload *upload = &driver->uploads.rows[row];
    const mserve_job *job = &driver->jobs[row];
    upload_finished record = {.starts = driver->starts, .conn = upload->conn, .upload = upload->upload, .outcome = job->outcome};
    uint32_t hashes = 0;
    if (job->outcome == UPLOAD_PUT_OK) {
        record.bytes = job->stored.bytes;
        record.parts = core_at_most_u8(job->stored.part_count, UPLOAD_PARTS_MAX);
        record.type = TYPES[job->stored.type];
        memcpy(record.hash, job->stored.whole, sizeof record.hash);
        for (uint32_t part = 0; part < job->stored.part_count; part++) {
            memcpy(driver->told + sizeof record + hashes, job->stored.parts[part], UPLOAD_HASH_BYTES);
            hashes += UPLOAD_HASH_BYTES;
        }
    }
    memcpy(driver->told, &record, sizeof record);
    return UPLOAD_FINISHED_BYTES + hashes;
}
