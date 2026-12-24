#include "tools/hwmeter/tests/hwtree.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { HWTREE_FILES = 128, HWTREE_SPACES = 4 };

typedef struct hwtree_file {
    const char *path;
    const char *text;
    int64_t error;
    size_t cut;
    uint32_t reads;
} hwtree_file;

static hwtree_file hwtree_files[HWTREE_FILES];

typedef struct hwtree_place {
    const char *path;
    hwspace space;
} hwtree_place;

static hwtree_place hwtree_places[HWTREE_SPACES];

static const hwtree_file hwtree_host_files[] = {
    {.path = "/proc/self/cgroup", .text = "0::/work/probe\n"},
    {.path = "/proc/stat",
     .text = "cpu  400 0 200 9000 50 0 0 0 0 0\n"
             "cpu0 100 0 50 2250 20 0 0 0 0 0\n"
             "cpu1 100 0 50 2250 30 0 0 0 0 0\n"
             "cpu2 100 0 50 2250 0 0 0 0 0 0\n"
             "cpu3 90 1 40 2250 0 2 3 4 7 0\n"
             "intr 1 2 3\n"},
    {.path = "/proc/meminfo",
     .text = "MemTotal:       67108864 kB\nMemFree:         1000000 kB\nMemAvailable:   40000000 kB\n"
             "Active(file):    3000000 kB\nInactive(file):  4000000 kB\nShmem:            500000 kB\n"
             "SReclaimable:     200000 kB\nSwapTotal:      33554432 kB\nSwapFree:       33000000 kB\n"},
    {.path = "/proc/pressure/cpu", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=1000\n"},
    {.path = "/proc/pressure/memory", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=2000\n"},
    {.path = "/proc/pressure/io", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=3000\n"},
    {.path = "/sys/fs/cgroup/cgroup.controllers", .text = "cpu memory\n"},
    {.path = "/sys/fs/cgroup/work/cgroup.controllers", .text = "cpu memory\n"},
    {.path = "/sys/fs/cgroup/work/probe/cgroup.controllers", .text = "memory\n"},
    {.path = "/sys/fs/cgroup/work/probe/memory.max", .text = "8589934592\n"},
    {.path = "/sys/fs/cgroup/work/box/cgroup.controllers", .text = "cpu memory\n"},
    {.path = "/sys/fs/cgroup/work/box/cpu.max", .text = "max 100000\n"},
    {.path = "/sys/fs/cgroup/work/box/cpu.stat", .text = "usage_usec 5000000\nuser_usec 4000000\nnr_periods 0\nnr_throttled 0\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.high", .text = "max\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.max", .text = "max\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.current", .text = "18253611008\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.stat",
     .text = "anon 17179869184\nfile 1073741824\nshmem 0\ninactive_file 536870912\nactive_file 268435456\nslab_reclaimable 268435456\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.swap.max", .text = "max\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.swap.current", .text = "1048576\n"},
    {.path = "/sys/fs/cgroup/work/box/cpu.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=100\n"},
    {.path = "/sys/fs/cgroup/work/box/memory.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=200\n"},
    {.path = "/sys/fs/cgroup/work/box/io.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=300\n"},
};

static const hwtree_file hwtree_box_files[] = {
    {.path = "/proc/self/cgroup", .text = "0::/\n"},
    {.path = "/sys/fs/cgroup/cpu.max", .text = "300000 100000\n"},
    {.path = "/sys/fs/cgroup/cpu.stat", .text = "usage_usec 7000000\nnr_periods 100\nnr_throttled 20\n"},
    {.path = "/sys/fs/cgroup/memory.high", .text = "max\n"},
    {.path = "/sys/fs/cgroup/memory.max", .text = "3221225472\n"},
    {.path = "/sys/fs/cgroup/memory.current", .text = "1073741824\n"},
    {.path = "/sys/fs/cgroup/memory.stat", .text = "shmem 104857600\ninactive_file 104857600\nactive_file 104857600\nslab_reclaimable 0\n"},
    {.path = "/sys/fs/cgroup/memory.swap.max", .text = "0\n"},
    {.path = "/sys/fs/cgroup/memory.swap.current", .text = "0\n"},
    {.path = "/sys/fs/cgroup/cpu.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=11\n"},
    {.path = "/sys/fs/cgroup/memory.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=22\n"},
    {.path = "/sys/fs/cgroup/io.pressure", .text = "some avg10=0.00 avg60=0.00 avg300=0.00 total=33\n"},
};

static hwtree_file *hwtree_find(const char *path) {
    for (size_t index = 0; index < HWTREE_FILES; index++) {
        if (hwtree_files[index].path != NULL && strcmp(hwtree_files[index].path, path) == 0) {
            return &hwtree_files[index];
        }
    }
    return NULL;
}

static hwtree_file *hwtree_take(const char *path) {
    hwtree_file *file = hwtree_find(path);
    for (size_t index = 0; index < HWTREE_FILES && file == NULL; index++) {
        file = hwtree_files[index].path == NULL ? &hwtree_files[index] : NULL;
    }
    if (file == NULL) {
        abort();
    }
    *file = (hwtree_file){.path = path, .cut = SIZE_MAX};
    return file;
}

void hwtree_put(const char *path, const char *text) {
    hwtree_take(path)->text = text;
}

void hwtree_fail(const char *path, int64_t error) {
    hwtree_take(path)->error = error;
}

void hwtree_cut(const char *path, size_t length) {
    hwtree_find(path)->cut = length;
}

uint32_t hwtree_reads(const char *path) {
    return hwtree_find(path)->reads;
}

void hwtree_drop(const char *prefix) {
    for (size_t index = 0; index < HWTREE_FILES; index++) {
        if (hwtree_files[index].path != NULL && strncmp(hwtree_files[index].path, prefix, strlen(prefix)) == 0) {
            hwtree_files[index].path = NULL;
        }
    }
}

void hwtree_host(void) {
    memset(hwtree_files, 0, sizeof hwtree_files);
    memset(hwtree_places, 0, sizeof hwtree_places);
    for (size_t index = 0; index < sizeof hwtree_host_files / sizeof hwtree_host_files[0]; index++) {
        hwtree_put(hwtree_host_files[index].path, hwtree_host_files[index].text);
    }
}

void hwtree_container(void) {
    hwtree_host();
    hwtree_drop("/sys/fs/cgroup/work");
    for (size_t index = 0; index < sizeof hwtree_box_files / sizeof hwtree_box_files[0]; index++) {
        hwtree_put(hwtree_box_files[index].path, hwtree_box_files[index].text);
    }
}

static int64_t hwtree_read_text(void *ctx, const char *path, char *into, size_t capacity) {
    hwtree_file *file = hwtree_find(path);
    size_t length;
    (void)ctx;
    if (file != NULL) {
        file->reads++;
    }
    if (file == NULL || file->text == NULL) {
        return file == NULL ? -ENOENT : -file->error;
    }
    length = strlen(file->text);
    length = length < file->cut ? length : file->cut;
    length = length < capacity ? length : capacity;
    memcpy(into, file->text, length);
    return (int64_t)length;
}

void hwtree_space(const char *path, hwspace space) {
    size_t index = 0;
    while (index < HWTREE_SPACES && hwtree_places[index].path != NULL && strcmp(hwtree_places[index].path, path) != 0) {
        index++;
    }
    if (index == HWTREE_SPACES) {
        abort();
    }
    hwtree_places[index] = (hwtree_place){path, space};
}

static bool hwtree_read_space(void *ctx, const char *path, hwspace *space) {
    (void)ctx;
    for (size_t index = 0; index < HWTREE_SPACES; index++) {
        if (hwtree_places[index].path != NULL && strcmp(hwtree_places[index].path, path) == 0) {
            *space = hwtree_places[index].space;
            return true;
        }
    }
    return false;
}

const hwread_ops hwtree_ops = {hwtree_read_text, hwtree_read_space};
