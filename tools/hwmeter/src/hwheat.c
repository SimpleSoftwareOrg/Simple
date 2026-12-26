#include "tools/hwmeter/hwheat.h"

#include "lib/base/core/parse.h"

enum { HWHEAT_EACH_MS = 60000, HWHEAT_SENSORS = 32, HWHEAT_TEXT_BYTES = 32, HWHEAT_DEGREE = 1000 };

static const char *const hwheat_processors[] = {"k10temp", "coretemp", "zenpower", "cpu_thermal"};
static const char *const hwheat_disk_folders[] = {"/device/hwmon", "/device/hwmon/hwmon"};

static core_str_t hwheat_text(hwread *reader, char *into) {
    int64_t length = reader->ops->read_text(reader->ctx, reader->path, into, HWHEAT_TEXT_BYTES);
    return core_str_trim((core_str_t){into, length < 0 ? 0u : (size_t)length});
}

static core_str_t hwheat_cpu_text(hwread *reader, uint32_t sensor, const char *file, char *into) {
    core_buf_t path;
    (void)core_buf_init(&path, reader->path, sizeof reader->path);
    core_buf_put_str(&path, core_str_from_cstr("/sys/class/hwmon/hwmon"));
    core_buf_put_u64(&path, sensor);
    core_buf_put_str(&path, core_str_from_cstr(file));
    return hwheat_text(reader, into);
}

static int64_t hwheat_degrees(core_str_t text) {
    uint64_t number = 0;
    return core_parse_u64(text, &number) && number <= INT64_MAX ? (int64_t)(number / HWHEAT_DEGREE) : HWLINE_UNKNOWN;
}

static uint32_t hwheat_find_cpu(hwread *reader) {
    char text[HWHEAT_TEXT_BYTES];
    uint32_t found = 0;
    for (uint32_t sensor = 0; sensor < HWHEAT_SENSORS; sensor++) {
        core_str_t name = hwheat_cpu_text(reader, sensor, "/name", text);
        for (size_t index = 0; index < sizeof hwheat_processors / sizeof hwheat_processors[0]; index++) {
            found |= core_str_eq(name, core_str_from_cstr(hwheat_processors[index])) ? UINT32_C(1) << sensor : 0u;
        }
    }
    return found;
}

static int64_t hwheat_cpu(hwread *reader, uint32_t sensors) {
    char text[HWHEAT_TEXT_BYTES];
    int64_t highest = HWLINE_UNKNOWN;
    for (uint32_t sensor = 0; sensor < HWHEAT_SENSORS; sensor++) {
        if ((sensors >> sensor & 1u) != 0u) {
            int64_t degrees = hwheat_degrees(hwheat_cpu_text(reader, sensor, "/temp1_input", text));
            if (degrees < 0) {
                return HWLINE_UNKNOWN;
            }
            highest = degrees > highest ? degrees : highest;
        }
    }
    return highest;
}

static int64_t hwheat_disk(hwread *reader, kerndevice device, uint32_t sensor) {
    char text[HWHEAT_TEXT_BYTES];
    core_buf_t path;
    (void)core_buf_init(&path, reader->path, sizeof reader->path);
    core_buf_put_str(&path, core_str_from_cstr("/sys/dev/block/"));
    core_buf_put_u64(&path, device.major);
    core_buf_put_char(&path, ':');
    core_buf_put_u64(&path, device.minor);
    core_buf_put_str(&path, core_str_from_cstr(hwheat_disk_folders[sensor / HWHEAT_SENSORS]));
    core_buf_put_u64(&path, sensor % HWHEAT_SENSORS);
    core_buf_put_str(&path, core_str_from_cstr("/temp1_input"));
    return hwheat_degrees(hwheat_text(reader, text));
}

static int64_t hwheat_watched(hwread *reader, const hwdisk_watched *folder, uint32_t *sensor) {
    int64_t degrees = folder->has_disk ? hwheat_disk(reader, folder->disk.device, *sensor) : HWLINE_UNKNOWN;
    for (uint32_t next = 0; folder->has_disk && degrees < 0 && next < 2u * HWHEAT_SENSORS; next++) {
        *sensor = next;
        degrees = hwheat_disk(reader, folder->disk.device, next);
    }
    return degrees;
}

void hwheat_read(hwread *reader, const hwdisk_shot *disks, int64_t steady_ms, hwheat *heat) {
    if (heat->started && steady_ms - heat->read_ms < HWHEAT_EACH_MS) {
        return;
    }
    heat->started = true;
    heat->read_ms = steady_ms;
    heat->cpu = hwheat_cpu(reader, heat->cpu_sensors);
    if (heat->cpu < 0) {
        heat->cpu_sensors = hwheat_find_cpu(reader);
        heat->cpu = hwheat_cpu(reader, heat->cpu_sensors);
    }
    for (uint32_t index = 0; index < HWDISK_FOLDERS; index++) {
        heat->disk[index] = hwheat_watched(reader, &disks->folder[index], &heat->disk_sensor[index]);
    }
}

void hwheat_fill(const hwheat *heat, hwline *line) {
    line->value[HWLINE_CPU_HEAT] = heat->cpu;
    line->value[HWLINE_DISK0_HEAT] = heat->disk[0];
    line->value[HWLINE_DISK1_HEAT] = heat->disk[1];
}
