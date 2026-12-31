#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evsaved/src/evsaved_internal.h"

bool evsaved_init(evsaved *saved, ports_kfs_t files, unsigned char *window, uint32_t window_bytes) {
    memset(saved, 0, sizeof *saved);
    if (window == NULL || window_bytes % EVSAVED_ALIGN != 0u) return false;
    if (window_bytes < EVSAVED_WINDOW_LEAST || window_bytes > EVSAVED_WINDOW_MOST) return false;
    saved->files = files;
    saved->window = window;
    saved->window_bytes = window_bytes;
    return true;
}

static bool evsaved_frame_read(const evsaved *saved, uint32_t file, evsaved_look *look) {
    if (!evsaved_exact(saved, file, 0, EVSAVED_HEAD_BYTES) || !evsaved_head_read(saved->window, look)) return false;
    if (!evsaved_exact(saved, file, look->size - EVSAVED_END_BYTES, EVSAVED_END_BYTES)) return false;
    return evsaved_end_read(saved->window, look);
}

static void evsaved_look_at(const evsaved *saved, uint32_t file, const unsigned char *key, evsaved_look *look) {
    size_t size = 0;
    ports_kfs_err_t err = saved->files.ops->read_all(saved->files.ctx, evsaved_file_name(file), (ports_room_t){NULL, 0}, &size);
    memset(look, 0, sizeof *look);
    if (err != PORTS_KFS_E_TOO_BIG || size < EVSAVED_HEAD_BYTES + EVSAVED_END_BYTES) return;
    look->size = size;
    if (!evsaved_frame_read(saved, file, look)) {
        memset(look, 0, sizeof *look);
        return;
    }
    look->whole = true;
    look->fits = memcmp(look->head.key, key, EVSAVED_KEY_BYTES) == 0;
}

static uint32_t evsaved_better(const evsaved_look *looks) {
    if (looks[0].fits != looks[1].fits) return looks[0].fits ? 0u : 1u;
    if (looks[0].whole != looks[1].whole) return looks[0].whole ? 0u : 1u;
    return looks[0].head.group > looks[1].head.group ? 0u : 1u;
}

static bool evsaved_walk(const evsaved *saved, evsaved_reading reading, uint32_t parts) {
    evsaved_entry entry;
    while (reading.index < parts) {
        if (!evsaved_entry_read(saved, &reading, &entry)) return false;
        if (!evsaved_body_read(saved, &reading, &entry, NULL)) return false;
    }
    return reading.place == reading.end;
}

static bool evsaved_adopt(evsaved *saved, uint32_t file, const evsaved_look *look) {
    evsaved_reading reading = {EVSAVED_HEAD_BYTES, look->size - EVSAVED_END_BYTES, file, 0};
    if (!evsaved_walk(saved, reading, look->head.parts)) return false;
    saved->reading = reading;
    saved->good = file;
    saved->good_parts = look->head.parts;
    saved->next = 1u - saved->good;
    return true;
}

evsaved_rc evsaved_find(evsaved *saved, const unsigned char key[EVSAVED_KEY_BYTES], evsaved_head *found) {
    evsaved_look looks[EVSAVED_FILES];
    uint32_t file;
    memset(found, 0, sizeof *found);
    if (saved->window == NULL) return EVSAVED_ARG;
    saved->state = EVSAVED_LOOKED;
    saved->good = EVSAVED_FILES;
    saved->good_parts = 0;
    for (file = 0; file < EVSAVED_FILES; file++) evsaved_look_at(saved, file, key, &looks[file]);
    for (file = evsaved_better(looks); looks[file].fits; file = evsaved_better(looks)) {
        if (evsaved_adopt(saved, file, &looks[file])) {
            *found = looks[file].head;
            return EVSAVED_OK;
        }
        memset(&looks[file], 0, sizeof looks[file]);
    }
    saved->next = 1u - file;
    return EVSAVED_NONE;
}
