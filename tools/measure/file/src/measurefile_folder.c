#include <string.h>

#include "tools/measure/file/src/measurefile_parts.h"

static const char folder_prefix[] = "m-";

static void note(measurefile_folder *seen, const ports_kfs_dirent_t *entry) {
    int64_t at_ms = 0;
    uint32_t start = 0;
    if (!measurefile_name_read((core_str_t){entry->name, entry->name_len}, &at_ms, &start)) return;
    seen->bytes += entry->size;
    seen->start = start > seen->start ? start : seen->start;
    if (seen->count == MEASUREFILE_REMOVED) return;
    memcpy(seen->oldest[seen->count].name, entry->name, entry->name_len + 1u);
    seen->oldest[seen->count].at_ms = at_ms;
    seen->oldest[seen->count].size = entry->size;
    seen->count++;
}

static bool note_page(measurefile_folder *seen, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const ports_kfs_dirent_t *entry = &seen->page[index];
        if (!core_str_starts_with((core_str_t){entry->name, entry->name_len}, core_str_from_cstr(folder_prefix))) return false;
        note(seen, entry);
    }
    return count > 0u;
}

bool measurefile_look(ports_kfs_t folder, measurefile_folder *seen) {
    char last[PORTS_KFS_NAME_MAX];
    core_str_t after = core_str_from_cstr(folder_prefix);
    uint32_t count = 0;
    bool more = true;
    memset(seen, 0, sizeof *seen);
    while (more) {
        if (folder.ops->list(folder.ctx, after, (ports_kfs_page_t){seen->page, MEASUREFILE_PAGE, &count, &more}) != PORTS_KFS_OK) return false;
        if (!note_page(seen, count)) return true;
        after = (core_str_t){last, seen->page[count - 1u].name_len};
        memcpy(last, seen->page[count - 1u].name, after.len);
    }
    return true;
}

static bool is_over(const measurefile *file, const measurefile_found *found) {
    int64_t age = file->begun_ms / MEASUREFILE_HOUR_MS - found->at_ms / MEASUREFILE_HOUR_MS;
    return age > file->settings.hours || file->seen.bytes > file->settings.bytes_most;
}

void measurefile_tidy(measurefile *file) {
    ports_kfs_t folder = file->settings.folder;
    file->tidied_ms = file->begun_ms;
    if (!measurefile_look(folder, &file->seen)) return;
    for (uint32_t index = 0; index < file->seen.count; index++) {
        const measurefile_found *found = &file->seen.oldest[index];
        if (!is_over(file, found) || strcmp(found->name, file->name) == 0) continue;
        if (folder.ops->remove(folder.ctx, core_str_from_cstr(found->name)) == PORTS_KFS_OK) file->seen.bytes -= found->size;
    }
}
