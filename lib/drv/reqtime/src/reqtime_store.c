#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/reqtime/src/reqtime_internal.h"
#include "lib/fmt/eutime/eutime.h"

enum { LOOK_EVERY = 64, REMOVES_MOST = 8 };

static const char NAME_HEAD[] = "times-";
static const int64_t DAY_US = INT64_C(86400000000);

typedef struct folder_look {
    uint64_t bytes;
    uint64_t today_bytes;
    char oldest[PORTS_KFS_NAME_MAX + 1];
} folder_look;

static int64_t day_of(const timerow *row) {
    return row->began_us <= 0 ? 0 : row->began_us / DAY_US;
}

static bool day_name(int64_t day, core_buf_t *name) {
    char text[EUTIME_DAY_TEXT_BYTES + 1];
    int32_t number = 0;
    if (!core_narrow_i32(day, &number)) return false;
    core_buf_put_str(name, core_str_from_cstr(NAME_HEAD));
    core_buf_put_str(name, (core_str_t){text, eutime_day_to_text(number, text, sizeof text)});
    core_buf_put_str(name, core_str_from_cstr(".rows"));
    return !core_buf_overflow(name);
}

static bool is_ours(const ports_kfs_dirent_t *entry) {
    return entry->name_len > sizeof NAME_HEAD - 1u && memcmp(entry->name, NAME_HEAD, sizeof NAME_HEAD - 1u) == 0;
}

static void count_entry(folder_look *look, const ports_kfs_dirent_t *entry, core_str_t today) {
    core_str_t name = {entry->name, entry->name_len};
    if (!is_ours(entry)) return;
    look->bytes += entry->size;
    if (core_str_eq(name, today)) {
        look->today_bytes = entry->size;
        return;
    }
    if (look->oldest[0] == '\0') memcpy(look->oldest, entry->name, sizeof look->oldest);
}

static bool folder_read(reqtime_store *store, core_str_t today, folder_look *look) {
    ports_kfs_dirent_t last = {.name_len = 0};
    bool more = true;
    memset(look, 0, sizeof *look);
    while (more) {
        core_str_t after = {last.name, last.name_len};
        uint32_t count = 0;
        ports_kfs_err_t result = store->files.ops->list(store->files.ctx, after, store->entries, REQTIME_ENTRIES, &count, &more);
        if (result != PORTS_KFS_OK || count > REQTIME_ENTRIES) return false;
        for (uint32_t index = 0; index < count; index++) count_entry(look, &store->entries[index], today);
        if (count == 0) return true;
        last = store->entries[count - 1u];
    }
    return true;
}

static bool make_room(reqtime_store *store, core_str_t today, uint64_t bytes) {
    folder_look look;
    for (uint32_t removed = 0; removed <= REMOVES_MOST; removed++) {
        if (!folder_read(store, today, &look)) return false;
        store->today_bytes = look.today_bytes;
        store->folder_bytes = look.bytes;
        if (look.bytes + bytes <= store->limits.folder_bytes) return true;
        if (look.oldest[0] == '\0') return false;
        if (store->files.ops->remove(store->files.ctx, core_str_from_cstr(look.oldest)) != PORTS_KFS_OK) return false;
    }
    return false;
}

static bool has_room(reqtime_store *store, int64_t day, core_str_t today, uint64_t bytes) {
    bool known = store->looked && store->day == day && store->writes % LOOK_EVERY != 0;
    if (!known || store->folder_bytes + bytes > store->limits.folder_bytes) store->looked = make_room(store, today, bytes);
    store->day = day;
    return store->looked && store->today_bytes + bytes <= store->limits.day_bytes;
}

static bool write_day(reqtime_store *store, uint32_t first, uint32_t count) {
    char room[PORTS_KFS_NAME_MAX];
    core_buf_t name;
    uint64_t bytes = (uint64_t)count * sizeof(timerow);
    int64_t day = day_of(&store->rows[first]);
    CORE_BUF_START(&name, room);
    if (!day_name(day, &name) || !has_room(store, day, core_buf_str(&name), bytes)) return false;
    store->writes++;
    if (store->files.ops->append_sync(store->files.ctx, core_buf_str(&name), &store->rows[first], bytes) != PORTS_KFS_OK) {
        store->looked = false;
        return false;
    }
    store->today_bytes += bytes;
    store->folder_bytes += bytes;
    return true;
}

static uint32_t same_day(const reqtime_store *store, uint32_t first) {
    uint32_t end = first + 1u;
    while (end < store->held && day_of(&store->rows[end]) == day_of(&store->rows[first])) end++;
    return end - first;
}

void reqtime_put(reqtime_store *store, timerow *row) {
    if (store->held >= REQTIME_ROWS) {
        store->lost += store->lost < UINT32_MAX ? 1u : 0u;
        return;
    }
    row->lost = store->lost;
    timerow_seal(row);
    store->rows[store->held] = *row;
    store->held++;
}

bool reqtime_store_flush(reqtime_store *store) {
    uint32_t first = 0;
    bool written = true;
    while (first < store->held) {
        uint32_t count = same_day(store, first);
        if (!write_day(store, first, count)) {
            store->lost = core_at_most_u32((uint64_t)store->lost + count, UINT32_MAX);
            written = false;
        }
        first += count;
    }
    store->held = 0;
    return written;
}
