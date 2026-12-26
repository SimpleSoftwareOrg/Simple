#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxuse/src/boxuse_parts.h"
#include "lib/fmt/kernkeys/kernkeys.h"

boxuse_amount boxuse_added(boxuse_amount sum, boxuse_amount more) {
    if (!sum.known || !more.known || more.value > UINT64_MAX - sum.value) {
        return (boxuse_amount){0, false};
    }
    return (boxuse_amount){sum.value + more.value, true};
}

boxuse_amount boxuse_grown(boxuse_amount before, boxuse_amount after) {
    if (!before.known || !after.known || after.value < before.value) {
        return (boxuse_amount){0, false};
    }
    return (boxuse_amount){after.value - before.value, true};
}

static boxuse_amount boxuse_sum(uint64_t left, uint64_t right) {
    return boxuse_added((boxuse_amount){left, true}, (boxuse_amount){right, true});
}

static int64_t boxuse_peek(boxuse *use, char *bytes, size_t capacity) {
    return use->config.sys->read(use->config.sys_ctx, use->path, bytes, capacity);
}

static bool boxuse_read_path(boxuse *use, core_str_t *text) {
    int64_t got = boxuse_peek(use, use->text, sizeof use->text);
    if (got < 0 || (uint64_t)got >= sizeof use->text) {
        return false;
    }
    *text = (core_str_t){use->text, (size_t)got};
    return true;
}

bool boxuse_read(boxuse *use, const char *file, core_str_t *text) {
    core_buf_t path;
    if (use->config.folder.len == 0) {
        return false;
    }
    (void)core_buf_init(&path, use->path, sizeof use->path);
    core_buf_put_str(&path, use->config.folder);
    core_buf_put_char(&path, '/');
    core_buf_put_str(&path, core_str_from_cstr(file));
    return boxuse_read_path(use, text);
}

static boxuse_amount boxuse_named(boxuse *use, const char *file, const char *name) {
    boxuse_amount amount = {0, false};
    core_str_t text;
    amount.known = boxuse_read(use, file, &text) && kernkeys_find(text, core_str_from_cstr(name), &amount.value);
    return amount;
}

static boxuse_amount boxuse_peak(boxuse *use) {
    kernlimit peak = {0};
    core_str_t text;
    bool known = boxuse_read(use, "memory.peak", &text) && kernkeys_limit(text, &peak) && !peak.none && peak.period_us == 0;
    return (boxuse_amount){peak.amount, known};
}

static int64_t boxuse_ask_disk(boxuse *use, kerndevice device, const char *file) {
    char byte;
    core_buf_t path;
    (void)core_buf_init(&path, use->path, sizeof use->path);
    core_buf_put_str(&path, core_str_from_cstr("/sys/dev/block/"));
    core_buf_put_u64(&path, device.major);
    core_buf_put_char(&path, ':');
    core_buf_put_u64(&path, device.minor);
    core_buf_put_str(&path, core_str_from_cstr(file));
    return boxuse_peek(use, &byte, sizeof byte);
}

static bool boxuse_add_disk(boxuse *use, const kerngroup_row *row, boxuse_counts *counts) {
    int64_t hardware = boxuse_ask_disk(use, row->device, "/device/uevent");
    if (hardware == -ENOENT) {
        return boxuse_ask_disk(use, row->device, "/uevent") >= 0;
    }
    if (hardware < 0 || counts->disks == BOXUSE_DISKS) {
        return false;
    }
    counts->disk[counts->disks] = (boxuse_disk){
        .device = row->device,
        .bytes = boxuse_sum(row->read_bytes, row->write_bytes),
        .operations = boxuse_sum(row->read_ops, row->write_ops),
    };
    counts->disks++;
    return true;
}

static void boxuse_count_disks(boxuse *use, boxuse_counts *counts) {
    core_str_t text = {NULL, 0};
    kerngroup_row row;
    kernrows rows;
    counts->disks_known = boxuse_read(use, "io.stat", &text);
    kerntables_open(&rows, text);
    while (counts->disks_known && kerntables_group(&rows, &row)) {
        counts->disks_known = boxuse_add_disk(use, &row, counts);
    }
    counts->disks_known = counts->disks_known && !rows.broken;
}

static bool boxuse_read_network(boxuse *use, core_str_t *text) {
    core_buf_t path;
    if (use->config.network.len == 0) {
        return false;
    }
    (void)core_buf_init(&path, use->path, sizeof use->path);
    core_buf_put_str(&path, use->config.network);
    return boxuse_read_path(use, text);
}

static boxuse_amount boxuse_network(boxuse *use) {
    boxuse_amount amount = {0, false};
    core_str_t text;
    kerncard_row row;
    kernrows rows;
    if (!boxuse_read_network(use, &text)) {
        return amount;
    }
    kerntables_open(&rows, text);
    while (kerntables_card(&rows, &row)) {
        if (core_str_eq(row.name, use->config.card)) {
            amount = boxuse_sum(row.in_bytes, row.out_bytes);
        }
    }
    amount.known = amount.known && !rows.broken;
    return amount;
}

void boxuse_count(boxuse *use, boxuse_counts *counts) {
    memset(counts, 0, sizeof *counts);
    counts->processor_us = boxuse_named(use, "cpu.stat", "usage_usec");
    counts->peak = boxuse_peak(use);
    counts->stops = boxuse_named(use, "memory.events", "oom_kill");
    counts->network = boxuse_network(use);
    boxuse_count_disks(use, counts);
}
