#include "tools/hwmeter/hwdisk.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/hwmeter/hwparts.h"

enum { HWDISK_SECTOR = 512, HWDISK_KIB = 1024, HWDISK_MILLE = 1000, HWDISK_NUMBER_BYTES = 32 };
enum { HWDISK_COLUMNS_EACH = HWLINE_DISK1_SIZE_KIB - HWLINE_DISK0_SIZE_KIB };

static int64_t hwdisk_peek(hwread *reader, kerndevice device, const char *file, char *into) {
    core_buf_t path;
    (void)core_buf_init(&path, reader->path, sizeof reader->path);
    core_buf_put_str(&path, core_str_from_cstr("/sys/dev/block/"));
    core_buf_put_u64(&path, device.major);
    core_buf_put_char(&path, ':');
    core_buf_put_u64(&path, device.minor);
    core_buf_put_char(&path, '/');
    core_buf_put_str(&path, core_str_from_cstr(file));
    return reader->ops->read_text(reader->ctx, reader->path, into, HWDISK_NUMBER_BYTES);
}

static bool hwdisk_same_device(kerndevice left, kerndevice right) {
    return left.major == right.major && left.minor == right.minor;
}

static bool hwdisk_whole(hwread *reader, kerndevice *device) {
    char text[HWDISK_NUMBER_BYTES];
    core_str_t major;
    core_str_t minor;
    uint64_t numbers[2];
    int64_t length;
    if (hwdisk_peek(reader, *device, "partition", text) < 0) {
        return true;
    }
    length = hwdisk_peek(reader, *device, "../dev", text);
    if (length <= 0 || !core_str_split_once((core_str_t){text, (size_t)length}, core_str_from_cstr(":"), &major, &minor)
        || !core_parse_u64(major, &numbers[0]) || !core_parse_u64(core_str_trim(minor), &numbers[1])) {
        return false;
    }
    *device = (kerndevice){(uint32_t)numbers[0], (uint32_t)numbers[1]};
    return numbers[0] <= UINT32_MAX && numbers[1] <= UINT32_MAX;
}

static void hwdisk_watch(hwread *reader, const char *path, hwdisk_watched *folder) {
    folder->has_space = reader->ops->space(reader->ctx, path, &folder->space);
    folder->has_disk = false;
    if (!folder->has_space || !hwdisk_whole(reader, &folder->space.device)) {
        folder->space.device = (kerndevice){0, 0};
    }
}

static bool hwdisk_take(const kerndisk_row *row, hwdisk_one *disk) {
    if (row->name.len > sizeof disk->name || row->read_sectors > INT64_MAX / HWDISK_SECTOR || row->write_sectors > INT64_MAX / HWDISK_SECTOR) {
        return false;
    }
    memset(disk, 0, sizeof *disk);
    memcpy(disk->name, row->name.ptr, row->name.len);
    disk->device = row->device;
    disk->done[HWDISK_READ_OPS] = row->read_ops;
    disk->done[HWDISK_WRITE_OPS] = row->write_ops;
    disk->done[HWDISK_READ_BYTES] = row->read_sectors * HWDISK_SECTOR;
    disk->done[HWDISK_WRITE_BYTES] = row->write_sectors * HWDISK_SECTOR;
    disk->write_ms = row->write_ms;
    disk->busy_ms = row->busy_ms;
    return true;
}

static bool hwdisk_add(hwread *reader, const kerndisk_row *row, hwdisk_shot *shot) {
    char text[HWDISK_NUMBER_BYTES];
    for (uint32_t index = 0; index < HWDISK_FOLDERS; index++) {
        hwdisk_watched *folder = &shot->folder[index];
        if (folder->has_space && hwdisk_same_device(folder->space.device, row->device)) {
            folder->has_disk = hwdisk_take(row, &folder->disk);
        }
    }
    if (hwdisk_peek(reader, row->device, "device/uevent", text) < 0) {
        return true;
    }
    if (shot->disks == HWDISK_MAX || !hwdisk_take(row, &shot->disk[shot->disks])) {
        return false;
    }
    shot->disks++;
    return true;
}

static bool hwdisk_rows(hwread *reader, hwdisk_shot *shot) {
    core_str_t text;
    kernrows rows;
    kerndisk_row row;
    bool known = hwread_file(reader, (core_str_t){NULL, 0}, "diskstats", &text);
    kerntables_open(&rows, text);
    while (kerntables_disk(&rows, &row)) {
        known = hwdisk_add(reader, &row, shot) && known;
    }
    for (uint32_t index = 0; rows.broken && index < HWDISK_FOLDERS; index++) {
        shot->folder[index].has_disk = false;
    }
    return known && !rows.broken;
}

static bool hwdisk_is_counted(const hwdisk_shot *shot, kerndevice device) {
    for (uint32_t index = 0; index < shot->disks; index++) {
        if (hwdisk_same_device(shot->disk[index].device, device)) {
            return true;
        }
    }
    return false;
}

static void hwdisk_given(hwread *reader, core_str_t group, hwdisk_shot *shot) {
    hwdisk_ours *ours = &shot->given[shot->givens++];
    core_str_t text;
    kernrows rows;
    kerngroup_row row;
    ours->known = hwread_file(reader, group, "io.stat", &text);
    kerntables_open(&rows, text);
    while (kerntables_group(&rows, &row)) {
        if (hwdisk_is_counted(shot, row.device)) {
            ours->done[HWDISK_READ_OPS] += row.read_ops;
            ours->done[HWDISK_WRITE_OPS] += row.write_ops;
            ours->done[HWDISK_READ_BYTES] += row.read_bytes;
            ours->done[HWDISK_WRITE_BYTES] += row.write_bytes;
        }
    }
    ours->known = ours->known && !rows.broken;
}

static void hwdisk_count_all(hwread *reader, const hwlevel_set *set, hwdisk_shot *shot) {
    shot->known = hwdisk_rows(reader, shot);
    for (uint32_t index = 0; index < set->givens; index++) {
        hwdisk_given(reader, set->given[index], shot);
    }
}

void hwdisk_read(hwread *reader, const hwlevel_set *set, const hwdisk_folders *folders, hwdisk_shot *shot) {
    memset(shot, 0, sizeof *shot);
    for (uint32_t index = 0; index < folders->count; index++) {
        hwdisk_watch(reader, folders->path[index], &shot->folder[index]);
    }
    hwdisk_count_all(reader, set, shot);
}

void hwdisk_read_counters(hwread *reader, const hwlevel_set *set, const hwdisk_shot *before, hwdisk_shot *shot) {
    memset(shot, 0, sizeof *shot);
    for (uint32_t index = 0; index < HWDISK_FOLDERS; index++) {
        shot->folder[index].space = before->folder[index].space;
        shot->folder[index].has_space = before->folder[index].has_space;
    }
    hwdisk_count_all(reader, set, shot);
}

static bool hwdisk_same(const hwdisk_one *before, const hwdisk_one *after) {
    return hwdisk_same_device(before->device, after->device) && memcmp(before->name, after->name, sizeof after->name) == 0;
}

static bool hwdisk_same_disks(const hwdisk_shot *before, const hwdisk_shot *after) {
    bool same = before->known && after->known && before->disks == after->disks;
    for (uint32_t index = 0; same && index < after->disks; index++) {
        same = hwdisk_same(&before->disk[index], &after->disk[index]);
    }
    return same;
}

static bool hwdisk_grow(const uint64_t *before, const uint64_t *after, uint64_t *growth) {
    for (uint32_t count = 0; count < HWDISK_COUNTS; count++) {
        uint64_t more = 0;
        if (!hwparts_grown(before[count], after[count], &more) || more > INT64_MAX / HWDISK_MILLE - growth[count]) {
            return false;
        }
        growth[count] += more;
    }
    return true;
}

static int64_t hwdisk_rate(const uint64_t *growth, hwdisk_count count, uint32_t span_ms) {
    uint64_t unit = count == HWDISK_READ_BYTES || count == HWDISK_WRITE_BYTES ? HWDISK_KIB : 1u;
    return (int64_t)(growth[count] * HWDISK_MILLE / span_ms / unit);
}

static void hwdisk_put_total(const uint64_t *growth, hwline *line, hwline_column first) {
    for (hwdisk_count count = HWDISK_READ_OPS; count < HWDISK_COUNTS; count++) {
        line->value[(uint32_t)first + 2u * (uint32_t)count] = hwdisk_rate(growth, count, line->span_ms);
    }
}

static void hwdisk_fill_all(const hwdisk_shot *before, const hwdisk_shot *after, hwline *line) {
    uint64_t total[HWDISK_COUNTS] = {0};
    uint64_t ours[HWDISK_COUNTS] = {0};
    bool total_known = true;
    bool ours_known = before->givens == after->givens;
    for (uint32_t index = 0; index < after->disks; index++) {
        total_known = total_known && hwdisk_grow(before->disk[index].done, after->disk[index].done, total);
    }
    for (uint32_t index = 0; index < after->givens; index++) {
        ours_known = ours_known && before->given[index].known && after->given[index].known
            && hwdisk_grow(before->given[index].done, after->given[index].done, ours);
    }
    if (total_known) {
        hwdisk_put_total(total, line, HWLINE_READ_OPS);
    }
    if (ours_known) {
        hwdisk_put_total(ours, line, HWLINE_READ_OPS_OURS);
    }
}

static void hwdisk_fill_disk(const hwdisk_one *before, const hwdisk_one *after, int64_t *value, uint32_t span_ms) {
    uint64_t growth[HWDISK_COUNTS] = {0};
    uint64_t busy = (uint64_t)hwparts_grown32(before->busy_ms, after->busy_ms) * HWDISK_MILLE / span_ms;
    uint64_t wait_us = (uint64_t)hwparts_grown32(before->write_ms, after->write_ms) * HWDISK_MILLE;
    if (!hwdisk_same(before, after) || !hwdisk_grow(before->done, after->done, growth)) {
        return;
    }
    value[HWLINE_DISK0_BUSY - HWLINE_DISK0_SIZE_KIB] = busy < HWDISK_MILLE ? (int64_t)busy : HWDISK_MILLE;
    if (growth[HWDISK_WRITE_OPS] > 0u) {
        value[HWLINE_DISK0_WRITE_WAIT_US - HWLINE_DISK0_SIZE_KIB] = (int64_t)(wait_us / growth[HWDISK_WRITE_OPS]);
    }
    value[HWLINE_DISK0_READ_KIB - HWLINE_DISK0_SIZE_KIB] = hwdisk_rate(growth, HWDISK_READ_BYTES, span_ms);
    value[HWLINE_DISK0_WRITE_KIB - HWLINE_DISK0_SIZE_KIB] = hwdisk_rate(growth, HWDISK_WRITE_BYTES, span_ms);
}

void hwdisk_fill(const hwdisk_shot *before, const hwdisk_shot *after, hwline *line) {
    if (hwdisk_same_disks(before, after)) {
        hwdisk_fill_all(before, after, line);
    }
    for (uint32_t index = 0; index < HWDISK_FOLDERS; index++) {
        int64_t *value = &line->value[HWLINE_DISK0_SIZE_KIB + index * HWDISK_COLUMNS_EACH];
        if (after->folder[index].has_space) {
            value[0] = after->folder[index].space.size_kib;
            value[HWLINE_DISK0_FREE_KIB - HWLINE_DISK0_SIZE_KIB] = after->folder[index].space.free_kib;
        }
        if (before->folder[index].has_disk && after->folder[index].has_disk) {
            hwdisk_fill_disk(&before->folder[index].disk, &after->folder[index].disk, value, line->span_ms);
        }
    }
}
