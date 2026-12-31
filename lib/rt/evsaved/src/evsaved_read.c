#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evsaved/src/evsaved_internal.h"

enum { ENTRY_LEAST = EVSAVED_PART_HEAD_BYTES + EVSAVED_PART_END_BYTES };

bool evsaved_exact(const evsaved *saved, uint32_t file, uint64_t place, uint32_t count) {
    const ports_kfs_t *files = &saved->files;
    size_t got = 0;
    ports_kfs_err_t err = files->ops->read_at(files->ctx, evsaved_file_name(file), (ports_kfs_window_t){place, saved->window, count}, &got);
    return err == PORTS_KFS_OK && got == count;
}

static bool evsaved_entry_named(const unsigned char *head, evsaved_entry *entry) {
    const unsigned char *zero = memchr(head, 0, sizeof entry->name);
    if (zero == NULL || zero == head) return false;
    memcpy(entry->name, head, sizeof entry->name);
    for (size_t index = strlen(entry->name); index < sizeof entry->name; index++) {
        if (entry->name[index] != 0) return false;
    }
    return true;
}

bool evsaved_entry_read(const evsaved *saved, const evsaved_reading *reading, evsaved_entry *entry) {
    const unsigned char *head = saved->window;
    uint64_t room = reading->end - reading->place;
    uint64_t length;
    if (room < ENTRY_LEAST || !evsaved_exact(saved, reading->file, reading->place, EVSAVED_PART_HEAD_BYTES)) return false;
    length = core_load_le64(head + EVSAVED_LENGTH_AT);
    if (length > EVSAVED_PART_MOST) return false;
    if (core_load_le32(head + EVSAVED_INDEX_AT) != reading->index) return false;
    if (core_load_le32(head + EVSAVED_PART_ZERO_AT) != 0u) return false;
    entry->count = length & UINT32_MAX;
    entry->body = EVSAVED_PART_HEAD_BYTES + evsaved_round8(entry->count);
    if (room - EVSAVED_PART_END_BYTES < entry->body) return false;
    return evsaved_entry_named(head, entry);
}

static void evsaved_lift(const evsaved *saved, const evsaved_entry *entry, uint32_t done, unsigned char *into) {
    uint32_t until = done + saved->window_bytes;
    uint32_t from = done < EVSAVED_PART_HEAD_BYTES ? EVSAVED_PART_HEAD_BYTES : done;
    uint32_t stop = until < EVSAVED_PART_HEAD_BYTES + entry->count ? until : EVSAVED_PART_HEAD_BYTES + entry->count;
    if (from < stop) memcpy(into + (from - EVSAVED_PART_HEAD_BYTES), saved->window + (from - done), stop - from);
}

bool evsaved_body_read(const evsaved *saved, evsaved_reading *reading, const evsaved_entry *entry, unsigned char *into) {
    uint32_t sum = 0;
    bool same;
    for (uint32_t done = 0; done < entry->body; done += saved->window_bytes) {
        uint32_t take = entry->body - done < saved->window_bytes ? entry->body - done : saved->window_bytes;
        if (!evsaved_exact(saved, reading->file, reading->place + done, take)) return false;
        sum = evsaved_chain(sum, saved->window, take);
        if (into != NULL) evsaved_lift(saved, entry, done, into);
    }
    if (!evsaved_exact(saved, reading->file, reading->place + entry->body, EVSAVED_PART_END_BYTES)) return false;
    same = core_load_le32(saved->window) == sum;
    reading->place += (uint64_t)entry->body + EVSAVED_PART_END_BYTES;
    reading->index++;
    return same && core_load_le32(saved->window + sizeof sum) == 0u;
}

static evsaved_rc evsaved_take(evsaved *saved, const evsaved_entry *entry, evsaved_room into, uint32_t *count) {
    if (entry->count > into.cap) {
        *count = entry->count;
        return EVSAVED_SMALL;
    }
    if (!evsaved_body_read(saved, &saved->reading, entry, into.bytes)) return EVSAVED_NONE;
    *count = entry->count;
    return EVSAVED_OK;
}

evsaved_rc evsaved_read_part(evsaved *saved, core_str_t name, evsaved_room into, uint32_t *count) {
    evsaved_reading *reading = &saved->reading;
    evsaved_entry entry;
    *count = 0;
    if (saved->state != EVSAVED_LOOKED || !evsaved_name_sound(name)) return EVSAVED_ARG;
    if (into.bytes == NULL && into.cap > 0u) return EVSAVED_ARG;
    for (uint32_t tried = 0; tried < saved->good_parts; tried++) {
        if (reading->index == saved->good_parts) {
            reading->index = 0;
            reading->place = EVSAVED_HEAD_BYTES;
        }
        if (!evsaved_entry_read(saved, reading, &entry)) return EVSAVED_NONE;
        if (core_str_eq(core_str_from_cstr(entry.name), name)) return evsaved_take(saved, &entry, into, count);
        reading->place += (uint64_t)entry.body + EVSAVED_PART_END_BYTES;
        reading->index++;
    }
    return EVSAVED_NONE;
}
