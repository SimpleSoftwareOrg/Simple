#include "lib/drv/boxuse/tests/boxusekit.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

enum { RUN_MS = 61000, SPACE_BYTES = 52428800 };

const char boxusekit_net[] = "/proc/71/net/dev";
const uint64_t boxusekit_mib = 1048576;

static const char box[] = "/groups/box";
static const char net_head[] = "Inter-|   Receive                                                |  Transmit\n"
                               " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n";
static const char net_fresh[] = "    lo:       0       0    0    0    0     0          0         0        0       0    0    0    0     0       0          0\n"
                                "  eth0:       0       0    0    0    0     0          0         0        0       0    0    0    0     0       0          0\n";
static const char net_used[] = "    lo:    4096       8    0    0    0     0          0         0     4096       8    0    0    0     0       0          0\n"
                               "  eth0: 6640703   52009    0    0    0     0          0         0  3129355   49975    0    0    0     0       0          0\n";
static const char events[] = "low 0\nhigh 0\nmax 0\noom 0\noom_kill 0\noom_group_kill 0\nsock_throttled 0\n";
static const char processor_fresh[] = "usage_usec 0\nuser_usec 0\nsystem_usec 0\nnice_usec 0\ncore_sched.force_idle_usec 0\n"
                                      "nr_periods 0\nnr_throttled 0\nthrottled_usec 0\nnr_bursts 0\nburst_usec 0\n";
static const char processor_used[] = "usage_usec 30691947\nuser_usec 27434369\nsystem_usec 3257578\nnice_usec 0\ncore_sched.force_idle_usec 0\n"
                                     "nr_periods 0\nnr_throttled 0\nthrottled_usec 0\nnr_bursts 0\nburst_usec 0\n";
static const char disks_used[] = "259:7 rbytes=435191808 wbytes=137244672 rios=106248 wios=33507 dbytes=0 dios=0\n"
                                 "259:0 rbytes=1553522688 wbytes=0 rios=25771 wios=0 dbytes=0 dios=0\n";
static const char memory_used[] = "anon 20725760\nfile 7692288\nkernel 2027520\nkernel_stack 475136\npagetables 733184\nsec_pagetables 0\n"
                                  "percpu 12104\nsock 0\nvmalloc 16384\nshmem 0\nzswap 0\nzswapped 0\nfile_mapped 5754880\nfile_dirty 0\n"
                                  "file_writeback 0\nswapcached 17879040\nanon_thp 0\nfile_thp 0\nshmem_thp 0\ninactive_anon 835584\n"
                                  "active_anon 19902464\ninactive_file 2707456\nactive_file 4984832\nunevictable 0\n";

static boxusekit_file files[BOXUSEKIT_FILES];
static boxuse use;
static boxuse_figures figures;
static char net_text[2][1024];

void boxusekit_empty(void) {
    memset(files, 0, sizeof files);
}

static boxusekit_file *find(const char *path) {
    for (size_t place = 0; place < BOXUSEKIT_FILES; place++) {
        if (files[place].path[0] == '\0' || strcmp(files[place].path, path) == 0) {
            return &files[place];
        }
    }
    return &files[BOXUSEKIT_FILES - 1];
}

void boxusekit_put(const char *path, const char *text) {
    boxusekit_file *file = find(path);
    (void)snprintf(file->path, sizeof file->path, "%s", path);
    file->text = text;
    file->refusal = 0;
}

void boxusekit_put_group(const char *file, const char *text) {
    char path[BOXUSEKIT_PATH];
    (void)snprintf(path, sizeof path, "%s/%s", box, file);
    boxusekit_put(path, text);
}

void boxusekit_put_number(const char *file, uint64_t number) {
    char path[BOXUSEKIT_PATH];
    boxusekit_file *kept;
    (void)snprintf(path, sizeof path, "%s/%s", box, file);
    kept = find(path);
    (void)snprintf(kept->number, sizeof kept->number, "%llu\n", (unsigned long long)number);
    boxusekit_put(path, kept->number);
}

void boxusekit_refuse(const char *path, int64_t refusal) {
    boxusekit_put(path, "");
    find(path)->refusal = refusal;
}

static int64_t kit_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    const boxusekit_file *file = find(path);
    size_t length;
    if (ctx != files || strcmp(file->path, path) != 0) {
        return -ENOENT;
    }
    if (file->refusal < 0) {
        return file->refusal;
    }
    length = strlen(file->text) < capacity ? strlen(file->text) : capacity;
    memcpy(bytes, file->text, length);
    return (int64_t)length;
}

const boxuse_sys boxusekit_sys = {kit_read};

void boxusekit_fresh(void) {
    boxusekit_empty();
    (void)snprintf(net_text[0], sizeof net_text[0], "%s%s", net_head, net_fresh);
    (void)snprintf(net_text[1], sizeof net_text[1], "%s%s", net_head, net_used);
    boxusekit_put("/sys/dev/block/259:0/device/uevent", "NVME_TRTYPE=pcie\n");
    boxusekit_put("/sys/dev/block/259:7/device/uevent", "");
    boxusekit_put(boxusekit_net, net_text[0]);
    boxusekit_put_group("cpu.stat", processor_fresh);
    boxusekit_put_group("memory.peak", "0\n");
    boxusekit_put_group("memory.max", "268435456\n");
    boxusekit_put_group("memory.events", events);
    boxusekit_put_group("memory.stat", "anon 0\nfile 0\nshmem 0\n");
    boxusekit_put_group("io.stat", "");
}

void boxusekit_normal(void) {
    boxusekit_put(boxusekit_net, net_text[1]);
    boxusekit_put_group("cpu.stat", processor_used);
    boxusekit_put_group("memory.peak", "197570560\n");
    boxusekit_put_group("memory.stat", memory_used);
    boxusekit_put_group("io.stat", disks_used);
}

boxuse_config boxusekit_config(void) {
    return (boxuse_config){&boxusekit_sys, files, core_str_from_cstr(box), core_str_from_cstr(boxusekit_net), core_str_from_cstr("eth0")};
}

boxuse *boxusekit_begin(void) {
    const boxuse_config config = boxusekit_config();
    return boxuse_begin(&use, &config) ? &use : NULL;
}

const boxuse_figures *boxusekit_report(void) {
    boxuse_report(&use, RUN_MS, SPACE_BYTES, &figures);
    return &figures;
}
