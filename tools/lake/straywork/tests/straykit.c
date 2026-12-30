#include "tools/lake/straywork/tests/straykit.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/sim/simfs/simfs.h"

enum { KIT_PROCESSES = 600, KIT_FILES = 256, KIT_BYTES = 1048576, KIT_HEAD = 6 };

static straykit_process kit_process[KIT_PROCESSES];
static uint32_t kit_count;
static uint32_t kit_reads;
static uint64_t kit_ticks;
static bool kit_more;
static simfs_t kit_files;
static _Alignas(16) uint8_t kit_storage[KIT_FILES * 256 + KIT_BYTES + 4096];
static char kit_content[KIT_BYTES + 1];

static void straykit_require(bool holds) {
    if (!holds) {
        abort();
    }
}

void straykit_clear(void) {
    memset(kit_process, 0, sizeof kit_process);
    kit_count = 0;
    kit_reads = 0;
    kit_more = false;
    kit_ticks = 1000;
    (void)straykit_put(1, "init", "/init.scope");
}

straykit_process *straykit_put(uint32_t process, const char *name, const char *group) {
    uint32_t place = 0;
    while (place < kit_count && kit_process[place].process < process) {
        place++;
    }
    if (place == kit_count || kit_process[place].process != process) {
        straykit_require(kit_count < KIT_PROCESSES);
        memmove(&kit_process[place + 1u], &kit_process[place], (kit_count - place) * sizeof kit_process[0]);
        kit_count++;
    }
    kit_process[place] = (straykit_process){.process = process, .state = 'R', .name = name, .group = group, .start = 50};
    return &kit_process[place];
}

straykit_process *straykit_find(uint64_t process) {
    for (uint32_t place = 0; place < kit_count; place++) {
        if (kit_process[place].process == process) {
            return &kit_process[place];
        }
    }
    return NULL;
}

void straykit_drop(uint32_t process) {
    straykit_process *found = straykit_find(process);
    if (found != NULL) {
        size_t place = (size_t)(found - kit_process);
        kit_count--;
        memmove(found, found + 1, (kit_count - place) * sizeof kit_process[0]);
    }
}

void straykit_busy(uint64_t ticks) {
    kit_ticks = ticks;
}

uint32_t straykit_reads(void) {
    return kit_reads;
}

bool straykit_asked_for_more(void) {
    return kit_more;
}

bool straykit_processes(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count) {
    (void)ctx;
    *count = 0;
    for (; *count < kit_count && *count < capacity; ++*count) {
        into[*count] = kit_process[*count].process;
    }
    return *count == kit_count;
}

static int straykit_print(const straykit_process *found, const char *file, char *into, size_t capacity) {
    if (strcmp(file, "stat") == 0) {
        kit_reads++;
        return snprintf(into, capacity, "%u (%s) %c 1 71 70 0 -1 4194304 492 0 0 0 %llu 0 5 6 20 0 1 0 %llu 18210816 1901 1844\n", found->process,
                        found->name, found->state, (unsigned long long)found->ticks, (unsigned long long)found->start);
    }
    if (strcmp(file, "cgroup") == 0) {
        return snprintf(into, capacity, "0::%s\n", found->group);
    }
    if (strcmp(file, "status") == 0) {
        return snprintf(into, capacity, "Name:\t%s\nVmPeak:\t  900000 kB\nVmHWM:\t%8llu kB\nVmRSS:\t       1 kB\n", found->name,
                        (unsigned long long)found->peak_kib);
    }
    kit_more = true;
    return snprintf(into, capacity, "planted-word\n");
}

static int64_t straykit_read_text(void *ctx, const char *path, char *into, size_t capacity) {
    core_str_t rest = core_str_from_cstr(path + KIT_HEAD);
    core_str_t number;
    core_str_t file;
    uint64_t process = 0;
    const straykit_process *found;
    (void)ctx;
    if (strcmp(path, "/proc/stat") == 0) {
        return snprintf(into, capacity, "cpu  %llu 0 0 9000 50 0 0 0 0 0\ncpu0 1 0 0 1 1 0 0 0 0 0\nintr 1 2 3\n", (unsigned long long)kit_ticks);
    }
    if (!core_str_split_once(rest, core_str_from_cstr("/"), &number, &file) || !core_parse_u64(number, &process)) {
        kit_more = true;
        return -ENOENT;
    }
    found = straykit_find(process);
    if (found != NULL && found->vanish != NULL && strcmp(found->vanish, file.ptr) == 0) {
        straykit_drop(found->process);
        return -ENOENT;
    }
    return found != NULL ? straykit_print(found, file.ptr, into, capacity) : -ENOENT;
}

const hwread_ops straykit_reading = {.read_text = straykit_read_text};

ports_kfs_t straykit_folder(void) {
    straykit_require(simfs_init(&kit_files, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_BYTES));
    return straykit_again();
}

ports_kfs_t straykit_again(void) {
    return simfs_port(&kit_files);
}

void straykit_full(bool full) {
    straykit_require(simfs_fault(&kit_files, &(simfs_fault_t){full ? SIMFS_FAULT_NO_SPACE : SIMFS_FAULT_NONE, 0}));
}

void straykit_remove(const char *name) {
    (void)simfs_remove(&kit_files, core_str_from_cstr(name));
}

void straykit_write(const char *name, const char *text) {
    straykit_remove(name);
    straykit_require(simfs_append_sync(&kit_files, core_str_from_cstr(name), text, strlen(text)) == PORTS_KFS_OK);
}

bool straykit_has(const char *name) {
    size_t size = 0;
    simfs_read read = {kit_content, KIT_BYTES, &size};
    bool found = simfs_read_all(&kit_files, core_str_from_cstr(name), &read) == PORTS_KFS_OK;
    kit_content[found ? size : 0u] = '\0';
    return found;
}

const char *straykit_text(const char *name) {
    (void)straykit_has(name);
    return kit_content;
}
