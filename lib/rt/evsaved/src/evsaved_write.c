#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evsaved/src/evsaved_internal.h"

evsaved_rc evsaved_begin(evsaved *saved, const evsaved_head *head) {
    const ports_kfs_t *files = &saved->files;
    ports_kfs_err_t err;
    if (saved->state == EVSAVED_NEW || head->parts > EVSAVED_PARTS_MOST) return EVSAVED_ARG;
    evsaved_head_put(saved->window, head);
    err = files->ops->replace(files->ctx, evsaved_file_name(saved->next), (ports_bytes_t){saved->window, EVSAVED_HEAD_BYTES}, EVSAVED_FILE_MODE);
    saved->state = err == PORTS_KFS_OK ? EVSAVED_WRITING : EVSAVED_LOOKED;
    saved->head_crc = core_load_le32(saved->window + EVSAVED_HEAD_CRC_AT);
    saved->parts = head->parts;
    saved->written = EVSAVED_HEAD_BYTES;
    saved->used = 0;
    saved->index = 0;
    saved->place = 0;
    saved->count = 0;
    saved->sum = 0;
    return evsaved_rc_of(err);
}

static evsaved_rc evsaved_flush(evsaved *saved) {
    const ports_kfs_t *files = &saved->files;
    ports_kfs_err_t err = files->ops->append_sync(files->ctx, evsaved_file_name(saved->next), saved->window, saved->used);
    saved->written += saved->used;
    saved->used = 0;
    if (err != PORTS_KFS_OK) saved->state = EVSAVED_LOOKED;
    return evsaved_rc_of(err);
}

static bool evsaved_part_sound(const evsaved *saved, const evsaved_input *part) {
    if (saved->state != EVSAVED_WRITING || saved->index >= saved->parts) return false;
    if (!evsaved_name_sound(part->name) || part->count > EVSAVED_PART_MOST) return false;
    if (part->bytes == NULL && part->count > 0u) return false;
    return saved->place == 0u || part->count == saved->count;
}

static void evsaved_fill(const evsaved *saved, const evsaved_input *part, uint32_t take) {
    unsigned char head[EVSAVED_PART_HEAD_BYTES] = {0};
    unsigned char *into = saved->window + saved->used;
    uint32_t until = saved->place + take;
    uint32_t from = saved->place < EVSAVED_PART_HEAD_BYTES ? EVSAVED_PART_HEAD_BYTES : saved->place;
    uint32_t stop = until < EVSAVED_PART_HEAD_BYTES + part->count ? until : EVSAVED_PART_HEAD_BYTES + part->count;
    memcpy(head, part->name.ptr, part->name.len);
    core_store_le64(head + EVSAVED_LENGTH_AT, part->count);
    core_store_le32(head + EVSAVED_INDEX_AT, saved->index);
    memset(into, 0, take);
    if (saved->place < EVSAVED_PART_HEAD_BYTES) {
        memcpy(into, head + saved->place, until < EVSAVED_PART_HEAD_BYTES ? take : EVSAVED_PART_HEAD_BYTES - saved->place);
    }
    if (from < stop) memcpy(into + (from - saved->place), part->bytes + (from - EVSAVED_PART_HEAD_BYTES), stop - from);
}

static void evsaved_part_close(evsaved *saved) {
    core_store_le64(saved->window + saved->used, saved->sum);
    saved->used += EVSAVED_PART_END_BYTES;
    saved->index++;
    saved->place = 0;
    saved->sum = 0;
}

evsaved_rc evsaved_part(evsaved *saved, const evsaved_input *part) {
    evsaved_rc result = EVSAVED_OK;
    uint32_t left;
    uint32_t take;
    bool done;
    if (!evsaved_part_sound(saved, part)) return EVSAVED_ARG;
    left = EVSAVED_PART_HEAD_BYTES + evsaved_round8(part->count) - saved->place;
    take = left < saved->window_bytes - saved->used ? left : saved->window_bytes - saved->used;
    evsaved_fill(saved, part, take);
    saved->sum = evsaved_chain(saved->sum, saved->window + saved->used, take);
    saved->used += take;
    saved->place += take;
    saved->count = part->count;
    done = take == left && saved->window_bytes - saved->used >= EVSAVED_PART_END_BYTES;
    if (done) evsaved_part_close(saved);
    if (saved->used == saved->window_bytes) result = evsaved_flush(saved);
    return result == EVSAVED_OK && !done ? EVSAVED_MORE : result;
}

static evsaved_rc evsaved_end_write(evsaved *saved) {
    uint64_t size = saved->written + saved->used + EVSAVED_END_BYTES;
    evsaved_rc result;
    evsaved_end_put(saved->window + saved->used, size, saved->parts, saved->head_crc);
    saved->used += EVSAVED_END_BYTES;
    result = evsaved_flush(saved);
    if (result != EVSAVED_OK) return result;
    saved->reading = (evsaved_reading){EVSAVED_HEAD_BYTES, size - EVSAVED_END_BYTES, saved->next, 0};
    saved->good = saved->next;
    saved->good_parts = saved->parts;
    saved->next = 1u - saved->next;
    saved->state = EVSAVED_LOOKED;
    return EVSAVED_OK;
}

evsaved_rc evsaved_end(evsaved *saved) {
    evsaved_rc result;
    if (saved->state != EVSAVED_WRITING || saved->index != saved->parts) return EVSAVED_ARG;
    if (saved->window_bytes - saved->used >= EVSAVED_END_BYTES) return evsaved_end_write(saved);
    result = evsaved_flush(saved);
    return result == EVSAVED_OK ? EVSAVED_MORE : result;
}
