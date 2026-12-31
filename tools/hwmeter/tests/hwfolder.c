#include "tools/hwmeter/tests/hwfolder.h"

#include <stdlib.h>
#include <string.h>

enum { HWFOLDER_FILES = 1024, HWFOLDER_BYTES = 4194304, HWFOLDER_SECONDS = 60, HWFOLDER_SECOND_MS = 1000, HWFOLDER_KNOWN = 16 };

typedef struct hwfolder_known {
    char name[PORTS_KFS_NAME_MAX + 1u];
    size_t size;
    size_t place;
} hwfolder_known;

static simfs_t hwfolder_files;
static _Alignas(16) uint8_t hwfolder_storage[HWFOLDER_FILES * 256 + HWFOLDER_BYTES + 4096];
static ports_kfs_ops_t hwfolder_ops;
static const ports_kfs_ops_t *hwfolder_inner;
static void (*hwfolder_append)(void);
static uint64_t hwfolder_left;
static uint64_t hwfolder_limit;
static ports_kfs_dirent_t hwfolder_entry;
static char hwfolder_content[HWFOLDER_BYTES + 1];
static char hwfolder_kept[HWFOLDER_BYTES];
static hwfolder_known hwfolder_files_known[HWFOLDER_KNOWN];
static hwline hwfolder_line;

static void hwfolder_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void hwfolder_leave_empty(core_str_t name) {
    hwfolder_require(simfs_fault(&hwfolder_files, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, UINT64_MAX}));
    (void)simfs_append_sync(&hwfolder_files, name, NULL, 0);
    hwfolder_require(simfs_fault(&hwfolder_files, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, hwfolder_limit}));
}

static ports_kfs_err_t hwfolder_append_sync(void *ctx, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_err_t appended;
    if (hwfolder_append != NULL) {
        hwfolder_append();
    }
    appended = hwfolder_inner->append_sync(ctx, name, bytes, count);
    if (appended != PORTS_KFS_OK) {
        hwfolder_leave_empty(name);
    }
    return appended;
}

static ports_kfs_err_t hwfolder_free_bytes(void *ctx, uint64_t *bytes) {
    (void)ctx;
    *bytes = hwfolder_left;
    return PORTS_KFS_OK;
}

ports_kfs_t hwfolder_open(void) {
    ports_kfs_t port;
    hwfolder_require(simfs_init(&hwfolder_files, (simfs_storage){hwfolder_storage, sizeof hwfolder_storage}, HWFOLDER_FILES, HWFOLDER_BYTES));
    port = simfs_port(&hwfolder_files);
    hwfolder_inner = port.ops;
    hwfolder_ops = *port.ops;
    hwfolder_ops.append_sync = hwfolder_append_sync;
    hwfolder_ops.free_bytes = hwfolder_free_bytes;
    hwfolder_append = NULL;
    hwfolder_left = UINT64_MAX;
    hwfolder_limit = UINT64_MAX;
    port.ops = &hwfolder_ops;
    return port;
}

void hwfolder_slow(void (*append)(void)) {
    hwfolder_append = append;
}

void hwfolder_free(uint64_t bytes) {
    hwfolder_left = bytes;
}

void hwfolder_fault(simfs_fault_kind_t kind, uint64_t arg) {
    if (kind == SIMFS_FAULT_NO_SPACE || kind == SIMFS_FAULT_NONE) {
        hwfolder_limit = kind == SIMFS_FAULT_NONE ? UINT64_MAX : arg;
    }
    hwfolder_require(simfs_fault(&hwfolder_files, &(simfs_fault_t){kind, arg}));
}

void hwfolder_put(const char *name, const char *text) {
    hwfolder_require(simfs_append_sync(&hwfolder_files, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK);
}

static size_t hwfolder_read(const char *name) {
    size_t size = 0;
    simfs_read read = {hwfolder_content, HWFOLDER_BYTES, &size};
    if (simfs_read_all(&hwfolder_files, core_str_from_cstr(name), &read) != PORTS_KFS_OK) {
        return SIZE_MAX;
    }
    hwfolder_content[size] = '\0';
    return size;
}

bool hwfolder_has(const char *name) {
    return hwfolder_read(name) != SIZE_MAX;
}

const char *hwfolder_text(const char *name) {
    return hwfolder_has(name) ? hwfolder_content : "";
}

static bool hwfolder_next(core_str_t prefix) {
    uint32_t count = 0;
    bool more = false;
    core_str_t after = {hwfolder_entry.name, hwfolder_entry.name_len};
    char last[PORTS_KFS_NAME_MAX];
    memcpy(last, after.ptr, after.len);
    after.ptr = last;
    ports_kfs_page_t page = {&hwfolder_entry, 1, &count, &more};
    hwfolder_require(hwfolder_inner->list(&hwfolder_files, after.len == 0u ? prefix : after, page) == PORTS_KFS_OK);
    return count == 1u && core_str_starts_with(core_str_from_cstr(hwfolder_entry.name), prefix);
}

void hwfolder_first(hwname_kind kind, char *name) {
    hwfolder_entry.name_len = 0;
    hwfolder_require(hwfolder_next(hwname_prefix(kind)));
    memcpy(name, hwfolder_entry.name, hwfolder_entry.name_len + 1u);
}

static void hwfolder_count_lines(hwfolder_tally *tally, size_t size) {
    core_str_t rest = {hwfolder_content, size};
    core_str_t text;
    tally->empty += size == 0u ? 1 : 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &text, &rest)) {
        text.len++;
        if (hwline_read(text, &hwfolder_line)) {
            tally->lines++;
            tally->lost += hwfolder_line.fold <= HWLINE_FOLD_MEAN ? hwfolder_line.value[HWLINE_LOST] : 0;
        }
    }
}

hwfolder_tally hwfolder_count(hwname_kind kind) {
    hwfolder_tally tally = {0};
    hwfolder_entry.name_len = 0;
    while (hwfolder_next(hwname_prefix(kind))) {
        tally.files++;
        hwfolder_count_lines(&tally, hwfolder_read(hwfolder_entry.name));
    }
    return tally;
}

void hwfolder_remember(void) {
    size_t place = 0;
    size_t count = 0;
    memset(hwfolder_files_known, 0, sizeof hwfolder_files_known);
    hwfolder_entry.name_len = 0;
    while (hwfolder_next((core_str_t){NULL, 0})) {
        hwfolder_known *known = &hwfolder_files_known[count++];
        hwfolder_require(count <= HWFOLDER_KNOWN);
        memcpy(known->name, hwfolder_entry.name, sizeof known->name);
        known->size = hwfolder_read(known->name);
        known->place = place;
        memcpy(hwfolder_kept + place, hwfolder_content, known->size);
        place += known->size;
    }
}

bool hwfolder_unchanged(void) {
    for (size_t index = 0; index < HWFOLDER_KNOWN && hwfolder_files_known[index].name[0] != '\0'; index++) {
        const hwfolder_known *known = &hwfolder_files_known[index];
        if (hwfolder_read(known->name) != known->size || memcmp(hwfolder_content, hwfolder_kept + known->place, known->size) != 0) {
            return false;
        }
    }
    return hwfolder_files_known[0].size > 0u;
}

void hwfolder_begin(hwfolder_run *run, ports_kfs_t folder) {
    memset(run, 0, sizeof *run);
    run->line = (hwline){.seen = 1, .fold = HWLINE_FOLD_ONE, .machine_len = 3, .machine = "box"};
    memset(run->line.value, UINT8_MAX, sizeof run->line.value);
    run->line.value[HWLINE_MEM_FREE] = 1000;
    hwkeep_open(&run->keep, folder, &hwkeep_usual);
}

void hwfolder_add(hwfolder_run *run, int64_t at_ms, uint32_t span_ms) {
    bool first = run->keep.waiting == 0u;
    int64_t minute = run->keep.first_ms / (HWFOLDER_SECONDS * HWFOLDER_SECOND_MS);
    run->minutes += first || minute != at_ms / (HWFOLDER_SECONDS * HWFOLDER_SECOND_MS) ? 1 : 0;
    run->given++;
    run->line.at_ms = at_ms;
    run->line.span_ms = span_ms;
    hwkeep_add(&run->keep, &run->line);
}

void hwfolder_minute(hwfolder_run *run, int64_t begin_ms) {
    for (int64_t second = 0; second < HWFOLDER_SECONDS; second++) {
        hwfolder_add(run, begin_ms + second * HWFOLDER_SECOND_MS, HWFOLDER_SECOND_MS);
    }
}

bool hwfolder_balanced(const hwfolder_run *run) {
    hwfolder_tally seconds = hwfolder_count(HWNAME_SECONDS);
    hwfolder_tally minutes = hwfolder_count(HWNAME_MINUTES);
    int64_t missing = run->given - seconds.lines + run->minutes * 3 - minutes.lines;
    return run->keep.waiting == 0u && missing == seconds.lost + run->keep.file[HWNAME_SECONDS].lost
        && missing == minutes.lost + run->keep.file[HWNAME_MINUTES].lost;
}
