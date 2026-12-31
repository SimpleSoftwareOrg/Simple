#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/io/posix_fs/foreign.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

enum { LOOK_EVERY = 64, NAME_HEAD_BYTES = 6 };

static const char NAME_HEAD[] = "times-";
static const char NAME_END[] = ".rows";
static const int64_t DAY_US = INT64_C(86400000000);

static int64_t day_of(const timerow *row) {
    return row->began_us <= 0 ? 0 : row->began_us / DAY_US;
}

bool reqtime_day_name(int64_t day, core_buf_t *name) {
    char text[EUTIME_DAY_TEXT_BYTES + 1];
    int32_t number = 0;
    if (!core_narrow_i32(day, &number)) return false;
    core_buf_put_str(name, core_str_from_cstr(NAME_HEAD));
    core_buf_put_str(name, (core_str_t){text, eutime_day_to_text(number, text, sizeof text)});
    core_buf_put_str(name, core_str_from_cstr(NAME_END));
    return !core_buf_overflow(name);
}

static bool day_in(core_str_t name, int32_t *day) {
    const size_t end = NAME_HEAD_BYTES + EUTIME_DAY_TEXT_BYTES;
    core_str_t rest;
    if (name.len != end + sizeof NAME_END - 1u || memcmp(name.ptr, NAME_HEAD, NAME_HEAD_BYTES) != 0) return false;
    rest = (core_str_t){name.ptr + end, sizeof NAME_END - 1u};
    return core_str_eq(rest, core_str_from_cstr(NAME_END)) &&
           eutime_day_from_text((core_str_t){name.ptr + NAME_HEAD_BYTES, EUTIME_DAY_TEXT_BYTES}, day);
}

static bool is_plain(const reqtime_store *store, const char *name) {
    posix_fs_foreign_look found = {.regular = false};
    int32_t file = 0;
    if (!core_narrow_i32(posix_fs_foreign_libc.open_file(NULL, store->files->dir_fd, name), &file) || file < 0) return false;
    if (posix_fs_foreign_libc.look(NULL, file, &found) != 0) found.regular = false;
    return posix_fs_foreign_libc.close(NULL, file) == 0 && found.regular;
}

static void count_entry(reqtime_store *store, const ports_kfs_dirent_t *entry, int64_t today) {
    reqtime_folder *look = &store->folder;
    int32_t day = 0;
    bool plain;
    if (!day_in((core_str_t){entry->name, entry->name_len}, &day)) return;
    plain = is_plain(store, entry->name);
    if (day == today) look->today_taken = !plain;
    if (!plain) return;
    look->bytes += entry->size;
    look->files++;
    if (day == today) look->today_bytes = entry->size;
    if (day == today || look->old_count >= REQTIME_REMOVES_MOST) return;
    look->old_days[look->old_count] = day;
    look->old_bytes[look->old_count] = entry->size;
    look->old_count++;
}

static bool folder_read(reqtime_store *store, int64_t today) {
    ports_kfs_dirent_t last = {.name_len = NAME_HEAD_BYTES};
    bool more = true;
    memset(&store->folder, 0, sizeof store->folder);
    memcpy(last.name, NAME_HEAD, NAME_HEAD_BYTES);
    while (more && memcmp(last.name, NAME_HEAD, NAME_HEAD_BYTES) == 0) {
        core_str_t after = {last.name, last.name_len};
        uint32_t count = 0;
        ports_kfs_err_t result = posix_fs_ops.list(store->files, after, (ports_kfs_page_t){store->entries, REQTIME_ENTRIES, &count, &more});
        if (result != PORTS_KFS_OK || count > REQTIME_ENTRIES) return false;
        for (uint32_t index = 0; index < count; index++) count_entry(store, &store->entries[index], today);
        if (count == 0) return true;
        last = store->entries[count - 1u];
    }
    return true;
}

static bool too_many(const reqtime_folder *look) {
    return look->files + (look->today_bytes == 0 ? 1u : 0u) > REQTIME_DAYS_MOST;
}

static void remove_old(reqtime_store *store, uint64_t bytes) {
    reqtime_folder *look = &store->folder;
    for (uint32_t index = 0; index < look->old_count; index++) {
        char room[PORTS_KFS_NAME_MAX];
        core_buf_t name;
        CORE_BUF_START(&name, room);
        if (!too_many(look) && look->bytes + bytes <= store->limits.folder_bytes) return;
        if (!reqtime_day_name(look->old_days[index], &name)) continue;
        if (posix_fs_ops.remove(store->files, core_buf_str(&name)) != PORTS_KFS_OK) continue;
        look->files--;
        look->bytes -= look->old_bytes[index];
    }
}

static bool look_again(reqtime_store *store, int64_t day, uint64_t bytes) {
    store->looked = false;
    if (!folder_read(store, day) || store->folder.today_taken) return false;
    remove_old(store, bytes);
    store->looked = !too_many(&store->folder);
    return true;
}

static bool folder_known(reqtime_store *store, int64_t day, uint64_t bytes) {
    bool known = store->looked && store->day == day && store->writes % LOOK_EVERY != 0;
    if (known && store->folder.bytes + bytes <= store->limits.folder_bytes) return true;
    return look_again(store, day, bytes);
}

static reqtime_kept has_room(reqtime_store *store, int64_t day, uint64_t bytes) {
    bool known;
    if (store->day_full && store->day == day) return REQTIME_DAY_FULL;
    known = folder_known(store, day, bytes);
    store->day = day;
    store->day_full = known && store->folder.today_bytes + bytes > store->limits.day_bytes;
    if (!known) return REQTIME_NOT_WRITTEN;
    if (store->day_full) return REQTIME_DAY_FULL;
    return store->folder.bytes + bytes > store->limits.folder_bytes ? REQTIME_FOLDER_FULL : REQTIME_KEPT;
}

static reqtime_kept write_day(reqtime_store *store, uint32_t first, uint32_t count) {
    char room[PORTS_KFS_NAME_MAX];
    core_buf_t name;
    uint64_t bytes = (uint64_t)count * sizeof(timerow);
    int64_t day = day_of(&store->rows[first]);
    reqtime_kept kept = has_room(store, day, bytes);
    CORE_BUF_START(&name, room);
    if (kept != REQTIME_KEPT) return kept;
    if (!reqtime_day_name(day, &name)) return REQTIME_NOT_WRITTEN;
    store->writes++;
    if (posix_fs_ops.append_sync(store->files, core_buf_str(&name), &store->rows[first], bytes) != PORTS_KFS_OK) {
        store->looked = false;
        return REQTIME_NOT_WRITTEN;
    }
    store->folder.today_bytes += bytes;
    store->folder.bytes += bytes;
    return REQTIME_KEPT;
}

static uint32_t same_day(const reqtime_store *store, uint32_t first) {
    uint32_t end = first + 1u;
    while (end < store->held && day_of(&store->rows[end]) == day_of(&store->rows[first])) end++;
    return end - first;
}

void reqtime_lose(reqtime_store *store, uint32_t count) {
    store->lost = core_at_most_u32((uint64_t)store->lost + count, UINT32_MAX);
}

void reqtime_put(reqtime_store *store, timerow *row, uint16_t layout) {
    if (store->held >= REQTIME_ROWS) {
        reqtime_lose(store, 1);
        return;
    }
    row->lost = store->lost;
    timerow_seal_as(row, layout);
    store->rows[store->held] = *row;
    store->held++;
}

reqtime_kept reqtime_store_flush(reqtime_store *store) {
    uint32_t first = 0;
    reqtime_kept worst = REQTIME_KEPT;
    while (first < store->held) {
        uint32_t count = same_day(store, first);
        reqtime_kept kept = write_day(store, first, count);
        if (kept != REQTIME_KEPT) {
            reqtime_lose(store, count);
            worst = kept;
        }
        first += count;
    }
    store->held = 0;
    return worst;
}
