#include "tools/measure/file/measurefile.h"

#include <string.h>

#include "tools/measure/file/src/measurefile_parts.h"

static const int64_t file_time_most_ms = INT64_C(7258118399999);

static void set_time(measurefile *file, int64_t now_ms) {
    if (now_ms >= 0 && now_ms <= file_time_most_ms) file->now_ms = now_ms;
}

static bool find_start(measurefile *file) {
    if (file->start != 0u) return true;
    if (!measurefile_look(file->settings.folder, &file->seen)) return false;
    file->start = file->seen.start < UINT32_MAX ? file->seen.start + 1u : UINT32_MAX;
    return true;
}

void measurefile_open(measurefile *file, const measurefile_settings *settings, int64_t now_ms) {
    memset(file, 0, sizeof *file);
    file->settings = *settings;
    set_time(file, now_ms);
    (void)find_start(file);
}

static bool no_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool is_new_name(const measurefile *file) {
    size_t size = 0;
    ports_kfs_t folder = file->settings.folder;
    return folder.ops->read_all(folder.ctx, core_str_from_cstr(file->name), (ports_room_t){NULL, 0}, &size) == PORTS_KFS_E_NOT_FOUND;
}

static bool begin_file(measurefile *file) {
    rawfile_opened opened;
    rawfile_open_args args = {.files = file->settings.folder, .random = file->settings.random, .guard = &file->guard,
                              .group_max = RAWFILE_MIN_GROUP_BYTES, .buffer = file->window, .buffer_bytes = sizeof file->window, .visit = no_visit};
    core_buf_t name;
    if (!find_start(file)) return false;
    (void)core_buf_init(&name, file->name, sizeof file->name);
    if (!measurefile_name_write(&name, file->begun_ms, file->start) || !is_new_name(file)) return false;
    file->records = 0;
    args.name = core_buf_str(&name);
    return rawfile_open(&file->raw, &args, &opened) == RAWFILE_OK;
}

static bool has_room(const measurefile *file) {
    uint64_t left = 0;
    ports_kfs_t folder = file->settings.folder;
    return folder.ops->free_bytes(folder.ctx, &left) != PORTS_KFS_OK || left >= file->settings.bytes_free;
}

static bool store(measurefile *file) {
    ports_kfs_t folder = file->settings.folder;
    if (rawfile_commit(&file->raw, file->group, file->used, sizeof file->group) == RAWFILE_OK) {
        file->records += file->waiting;
        file->number_written = file->number;
        file->lost_told = file->lost_waiting;
        return true;
    }
    if (file->guard.poisoned) (void)rawfile_unpoison(folder, core_str_from_cstr(file->name));
    file->guard.poisoned = false;
    if (file->records == 0u) (void)folder.ops->remove(folder.ctx, core_str_from_cstr(file->name));
    return false;
}

static void begin_or_tidy(measurefile *file, bool room) {
    bool begun = room && begin_file(file);
    if (!begun) file->name[0] = '\0';
    if (begun || file->tidied_ms / MEASUREFILE_HOUR_MS != file->begun_ms / MEASUREFILE_HOUR_MS) measurefile_tidy(file);
}

static void write_group(measurefile *file) {
    bool room;
    if (file->used == 0u) return;
    room = has_room(file);
    if (!rawfile_is_open(&file->raw)) begin_or_tidy(file, room);
    if (!room || !rawfile_is_open(&file->raw) || !store(file)) file->lost += file->said;
    file->used = 0;
    file->waiting = 0;
    file->said = 0;
}

static void finish_file(measurefile *file) {
    write_group(file);
    if (!rawfile_is_open(&file->raw)) return;
    measurefile_begin_group(file);
    measurefile_put_closed(file);
    write_group(file);
    rawfile_close(&file->raw);
}

void measurefile_turn(measurefile *file, int64_t now_ms) {
    int64_t begun_ms = file->begun_ms;
    set_time(file, now_ms);
    if (file->now_ms / MEASUREFILE_HOUR_MS != begun_ms / MEASUREFILE_HOUR_MS) {
        finish_file(file);
    } else if (file->now_ms < begun_ms || file->now_ms - begun_ms >= MEASUREFILE_GROUP_MS) {
        write_group(file);
    }
}

void measurefile_close(measurefile *file) {
    finish_file(file);
}

static bool fits(const measurefile *file, uint32_t bytes) {
    uint32_t most = rawfile_is_open(&file->raw) ? MEASUREFILE_GROUP_BYTES : MEASUREFILE_FIRST_GROUP_BYTES;
    return file->used + rawfile_event_bytes(RAWFILE_EVENT, bytes) <= most;
}

void measurefile_add(measurefile *file, const ev_head *head, const unsigned char *payload) {
    if (!measurefile_is_sound(file, head, payload)) {
        file->lost++;
        return;
    }
    if (!fits(file, head->len)) write_group(file);
    if (file->used == 0u) measurefile_begin_group(file);
    measurefile_put(file, MEASUREFILE_SAID, head, payload);
    measurefile_remember(file, head, payload);
    if (head->kind != measurefile_kind(&measure_source_entry)) file->said++;
}
