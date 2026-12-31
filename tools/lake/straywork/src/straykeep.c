#include "tools/lake/straywork/straykeep.h"

#include <stddef.h>
#include <string.h>

enum { STRAYKEEP_TICK_MS = 10, STRAYKEEP_MODE = 0600 };

typedef enum { STRAYKEEP_READ = 0, STRAYKEEP_MISSING, STRAYKEEP_BROKEN } straykeep_found;

static const char *const straykeep_prefixes[STRAYKEEP_KINDS] = {[STRAYKEEP_STRAYS] = "stray-", [STRAYKEEP_DAY] = "strayday-"};

bool straykeep_put_name(core_buf_t *into, straykeep_kind kind, int32_t day) {
    core_buf_put_str(into, core_str_from_cstr(straykeep_prefixes[kind]));
    if (!strayday_put_date(into, day)) {
        return false;
    }
    core_buf_put_str(into, core_str_from_cstr(".csv"));
    return !core_buf_overflow(into);
}

bool straykeep_take_name(core_str_t name, straykeep_kind kind, int32_t *day) {
    core_str_t prefix = core_str_from_cstr(straykeep_prefixes[kind]);
    core_str_t date;
    core_str_t behind;
    if (!core_str_starts_with(name, prefix)) {
        return false;
    }
    name = (core_str_t){name.ptr + prefix.len, name.len - prefix.len};
    return core_str_split_once(name, core_str_from_cstr(".csv"), &date, &behind) && behind.len == 0u && strayday_take_date(date, day);
}

void straykeep_open(straykeep *keep, ports_kfs_t folder) {
    memset(keep, 0, sizeof *keep);
    keep->folder = folder;
    (void)core_buf_init(&keep->text, keep->storage, sizeof keep->storage);
}

static straykeep_found straykeep_read_day(straykeep *keep, int32_t day, strayday *into) {
    char name[STRAYKEEP_NAME_MAX];
    core_buf_t buffer;
    size_t size = 0;
    ports_kfs_err_t read;
    (void)core_buf_init(&buffer, name, sizeof name);
    if (!straykeep_put_name(&buffer, STRAYKEEP_DAY, day)) {
        return STRAYKEEP_BROKEN;
    }
    read = keep->folder.ops->read_all(keep->folder.ctx, core_buf_str(&buffer), (ports_room_t){keep->line, sizeof keep->line}, &size);
    if (read == PORTS_KFS_E_NOT_FOUND) {
        return STRAYKEEP_MISSING;
    }
    return read == PORTS_KFS_OK && strayday_read((core_str_t){keep->line, size}, into) && into->day == day ? STRAYKEEP_READ : STRAYKEEP_BROKEN;
}

static bool straykeep_is_old(core_str_t name, int32_t today) {
    for (straykeep_kind kind = STRAYKEEP_STRAYS; kind < STRAYKEEP_KINDS; kind++) {
        int32_t day = 0;
        if (straykeep_take_name(name, kind, &day)) {
            return day < today - STRAYKEEP_DAYS;
        }
    }
    return false;
}

static bool straykeep_tidy_page(const straykeep *keep, uint32_t count, int32_t today) {
    for (uint32_t index = 0; index < count; index++) {
        core_str_t name = {keep->entry[index].name, keep->entry[index].name_len};
        if (!core_str_starts_with(name, core_str_from_cstr("stray"))) {
            return false;
        }
        if (straykeep_is_old(name, today)) {
            (void)keep->folder.ops->remove(keep->folder.ctx, name);
        }
    }
    return count > 0u;
}

static void straykeep_tidy(straykeep *keep, int32_t today) {
    char last[PORTS_KFS_NAME_MAX];
    core_str_t after = core_str_from_cstr("stray");
    uint32_t count = 0;
    bool more = true;
    while (more && keep->folder.ops->list(keep->folder.ctx, after, (ports_kfs_page_t){keep->entry, STRAYKEEP_PAGE, &count, &more}) == PORTS_KFS_OK
           && straykeep_tidy_page(keep, count, today)) {
        after = (core_str_t){last, keep->entry[count - 1u].name_len};
        memcpy(last, keep->entry[count - 1u].name, after.len);
    }
}

bool straykeep_begin(straykeep *keep, int32_t day) {
    strayday begun = strayday_begin(day);
    straykeep_found found = keep->folder.ops == NULL ? STRAYKEEP_MISSING : straykeep_read_day(keep, day, &begun);
    if (found == STRAYKEEP_BROKEN) {
        return false;
    }
    keep->day = begun;
    keep->marked = keep->day.strays > 0u;
    if (keep->folder.ops != NULL) {
        straykeep_tidy(keep, day);
    }
    return true;
}

static void straykeep_number(core_buf_t *into, uint64_t number) {
    core_buf_put_char(into, ',');
    core_buf_put_u64(into, number);
}

void straykeep_row(straykeep *keep, const straylook_row *row, core_str_t name) {
    core_buf_t *text = &keep->text;
    if (core_buf_len(text) + STRAYKEEP_ROW_MAX >= STRAYKEEP_TEXT_MAX) {
        return;
    }
    core_buf_put_str(text, core_str_from_cstr("stray"));
    straykeep_number(text, (uint64_t)row->first_ms);
    straykeep_number(text, (uint64_t)row->last_ms);
    core_buf_put_char(text, ',');
    core_buf_put_str(text, name);
    core_buf_put_char(text, ',');
    core_buf_put(text, row->group, row->group_bytes);
    straykeep_number(text, row->ticks * STRAYKEEP_TICK_MS);
    core_buf_put_char(text, ',');
    if (row->peak_kib > 0u) {
        core_buf_put_u64(text, row->peak_kib);
    }
    core_buf_put_char(text, '\n');
}

static bool straykeep_save_day(straykeep *keep) {
    char name[STRAYKEEP_NAME_MAX];
    core_buf_t file;
    core_buf_t line;
    core_str_t text;
    (void)core_buf_init(&file, name, sizeof name);
    (void)core_buf_init(&line, keep->line, sizeof keep->line);
    if (!straykeep_put_name(&file, STRAYKEEP_DAY, keep->day.day) || !strayday_write(&line, &keep->day)) {
        return false;
    }
    text = core_buf_str(&line);
    if (keep->folder.ops->replace(keep->folder.ctx, core_buf_str(&file), (ports_bytes_t){text.ptr, text.len}, STRAYKEEP_MODE) != PORTS_KFS_OK) {
        return false;
    }
    keep->marked = keep->day.strays > 0u;
    return true;
}

bool straykeep_save(straykeep *keep) {
    char name[STRAYKEEP_NAME_MAX];
    core_buf_t file;
    core_str_t text = core_buf_str(&keep->text);
    if (!straykeep_save_day(keep)) {
        return false;
    }
    if (text.len == 0u) {
        return true;
    }
    (void)core_buf_init(&file, name, sizeof name);
    if (!straykeep_put_name(&file, STRAYKEEP_STRAYS, keep->day.day)
        || keep->folder.ops->append_sync(keep->folder.ctx, core_buf_str(&file), text.ptr, text.len) != PORTS_KFS_OK) {
        return false;
    }
    core_buf_truncate(&keep->text, 0);
    return true;
}

uint32_t straykeep_clean_days(straykeep *keep, int32_t today) {
    uint32_t days = 0;
    strayday day;
    for (int32_t back = 1; back <= STRAYKEEP_DAYS; back++) {
        if (straykeep_read_day(keep, today - back, &day) != STRAYKEEP_READ || strayday_judge(&day) != STRAYDAY_CLEAN) {
            return days;
        }
        days++;
    }
    return days;
}
