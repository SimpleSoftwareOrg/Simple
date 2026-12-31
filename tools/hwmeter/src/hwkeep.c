#include "tools/hwmeter/hwkeep.h"

#include <string.h>

enum { HWKEEP_REMOVED_MAX = 2, HWKEEP_MINUTE_MS = 60000, HWKEEP_HOUR_MS = 3600000, HWKEEP_DAY_MS = 86400000 };

static const uint64_t hwkeep_least_free = UINT64_C(2) << 30u;
static const int64_t hwkeep_period_ms[HWNAME_KINDS] = {[HWNAME_SECONDS] = HWKEEP_HOUR_MS, [HWNAME_MINUTES] = HWKEEP_DAY_MS};

const hwkeep_days hwkeep_usual = {{[HWNAME_SECONDS] = 14, [HWNAME_MINUTES] = 731}};

void hwkeep_open(hwkeep *keep, ports_kfs_t folder, const hwkeep_days *days) {
    memset(keep, 0, sizeof *keep);
    keep->folder = folder;
    keep->days = *days;
    (void)core_buf_init(&keep->text, keep->storage, sizeof keep->storage);
    (void)hwline_write_header(&keep->text);
    keep->header = core_buf_len(&keep->text);
}

static void hwkeep_lose(hwkeep *keep, uint32_t lines) {
    for (hwname_kind kind = HWNAME_SECONDS; kind < HWNAME_KINDS; kind++) {
        keep->file[kind].lost += lines;
    }
}

static ports_kfs_err_t hwkeep_probe(const hwkeep *keep, const hwkeep_file *file, size_t *size) {
    ports_kfs_err_t found = keep->folder.ops->read_all(keep->folder.ctx, core_str_from_cstr(file->name), (ports_room_t){NULL, 0}, size);
    return found == PORTS_KFS_E_TOO_BIG ? PORTS_KFS_OK : found;
}

static bool hwkeep_start(hwkeep *keep, hwname_kind kind) {
    hwkeep_file *file = &keep->file[kind];
    core_buf_t name;
    (void)core_buf_init(&name, file->name, sizeof file->name);
    file->size = 0;
    file->period = keep->first_ms / hwkeep_period_ms[kind];
    file->open = hwname_write(&name, kind, keep->first_ms) && hwkeep_probe(keep, file, &file->size) == PORTS_KFS_E_NOT_FOUND;
    return file->open;
}

static uint32_t hwkeep_arrived(const hwkeep *keep, const hwkeep_file *file, core_str_t text) {
    size_t size = 0;
    uint32_t lines = 0;
    if (hwkeep_probe(keep, file, &size) != PORTS_KFS_OK || size < file->size) {
        return 0;
    }
    size -= file->size;
    for (size_t place = 0; place < size && place < text.len; place++) {
        lines += text.ptr[place] == '\n' ? 1u : 0u;
    }
    return file->size == 0u && lines > 0u ? lines - 1u : lines;
}

static bool hwkeep_is_old(const hwkeep *keep, hwname_kind kind, int64_t began_ms) {
    return began_ms <= keep->first_ms - hwkeep_period_ms[kind] - keep->days.day[kind] * HWKEEP_DAY_MS;
}

static bool hwkeep_tidy_page(hwkeep *keep, hwname_kind kind, uint32_t count, uint32_t *left) {
    for (uint32_t index = 0; index < count; index++) {
        core_str_t name = {keep->entry[index].name, keep->entry[index].name_len};
        int64_t began_ms = 0;
        if (*left == 0u || !core_str_starts_with(name, hwname_prefix(kind))) {
            return false;
        }
        if (hwname_read(name, kind, &began_ms)) {
            if (!hwkeep_is_old(keep, kind, began_ms)) {
                return false;
            }
            (void)keep->folder.ops->remove(keep->folder.ctx, name);
            --*left;
        }
    }
    return count > 0u;
}

static void hwkeep_tidy(hwkeep *keep, hwname_kind kind) {
    char last[PORTS_KFS_NAME_MAX];
    core_str_t after = hwname_prefix(kind);
    uint32_t left = HWKEEP_REMOVED_MAX;
    uint32_t count = 0;
    bool more = true;
    while (more && keep->folder.ops->list(keep->folder.ctx, after, (ports_kfs_page_t){keep->entry, HWKEEP_PAGE, &count, &more}) == PORTS_KFS_OK
           && hwkeep_tidy_page(keep, kind, count, &left)) {
        after = (core_str_t){last, keep->entry[count - 1u].name_len};
        memcpy(last, keep->entry[count - 1u].name, after.len);
    }
}

static void hwkeep_drop_empty(const hwkeep *keep, const hwkeep_file *file) {
    size_t size = 0;
    if (hwkeep_probe(keep, file, &size) == PORTS_KFS_OK && size == 0u) {
        (void)keep->folder.ops->remove(keep->folder.ctx, core_str_from_cstr(file->name));
    }
}

static uint32_t hwkeep_append(hwkeep *keep, hwkeep_file *file, core_str_t text, uint32_t lines) {
    if (keep->folder.ops->append_sync(keep->folder.ctx, core_str_from_cstr(file->name), text.ptr, text.len) != PORTS_KFS_OK) {
        lines = hwkeep_arrived(keep, file, text);
        file->open = false;
        hwkeep_drop_empty(keep, file);
    }
    file->lost -= lines > 0u ? file->told : 0;
    file->size += text.len;
    return lines;
}

static void hwkeep_put(hwkeep *keep, hwname_kind kind, uint32_t lines) {
    hwkeep_file *file = &keep->file[kind];
    bool fresh = !file->open || file->period != keep->first_ms / hwkeep_period_ms[kind];
    core_str_t text = core_buf_str(&keep->text);
    if (!fresh) {
        text = (core_str_t){text.ptr + keep->header, text.len - keep->header};
    }
    if (!fresh || hwkeep_start(keep, kind)) {
        lines -= hwkeep_append(keep, file, text, lines);
    }
    hwkeep_lose(keep, lines);
    if (fresh && file->open) {
        hwkeep_tidy(keep, kind);
    }
}

static bool hwkeep_has_room(const hwkeep *keep) {
    uint64_t left = 0;
    return keep->folder.ops->free_bytes(keep->folder.ctx, &left) != PORTS_KFS_OK || left >= hwkeep_least_free;
}

static void hwkeep_put_minute(hwkeep *keep) {
    hwkeep_file *file = &keep->file[HWNAME_MINUTES];
    file->told = file->lost;
    core_buf_truncate(&keep->text, keep->header);
    for (hwline_fold fold = HWLINE_FOLD_MEAN; fold <= HWLINE_FOLD_MAX; fold++) {
        (void)hwfold_line(&keep->minute, fold, &keep->summary);
        keep->summary.value[HWLINE_LOST] = file->told;
        (void)hwline_write(&keep->text, &keep->summary);
    }
    hwkeep_put(keep, HWNAME_MINUTES, HWLINE_FOLD_MAX - HWLINE_FOLD_MEAN + 1);
    core_buf_truncate(&keep->text, keep->header);
}

bool hwkeep_flush(hwkeep *keep) {
    if (keep->waiting > 0u) {
        if (hwkeep_has_room(keep)) {
            hwkeep_put(keep, HWNAME_SECONDS, keep->waiting);
        } else {
            hwkeep_lose(keep, keep->waiting);
        }
        hwkeep_put_minute(keep);
        keep->waiting = 0;
    }
    return keep->file[HWNAME_SECONDS].lost == 0 && keep->file[HWNAME_MINUTES].lost == 0;
}

void hwkeep_add(hwkeep *keep, hwline *line) {
    if (keep->waiting == HWKEEP_LINES_MAX || (keep->waiting > 0u && line->at_ms / HWKEEP_MINUTE_MS != keep->first_ms / HWKEEP_MINUTE_MS)) {
        (void)hwkeep_flush(keep);
    }
    line->value[HWLINE_LOST] = 0;
    if (keep->waiting == 0u) {
        keep->file[HWNAME_SECONDS].told = keep->file[HWNAME_SECONDS].lost;
        line->value[HWLINE_LOST] = keep->file[HWNAME_SECONDS].told;
        keep->first_ms = line->at_ms;
        hwfold_begin(&keep->minute);
    }
    if (hwfold_add(&keep->minute, line) && hwline_write(&keep->text, line)) {
        keep->waiting++;
    } else {
        hwkeep_lose(keep, 1);
    }
}
