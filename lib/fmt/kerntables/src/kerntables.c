#include "lib/fmt/kerntables/kerntables.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"

enum { KERNTABLES_CARD_NUMBERS = 16, KERNTABLES_CARD_BYTES_OUT = 8 };

enum {
    DISK_READS,
    DISK_READS_MERGED,
    DISK_SECTORS_READ,
    DISK_MS_READING,
    DISK_WRITES,
    DISK_WRITES_MERGED,
    DISK_SECTORS_WRITTEN,
    DISK_MS_WRITING,
    DISK_IN_FLIGHT,
    DISK_MS_BUSY,
    DISK_MS_WEIGHTED,
    KERNTABLES_DISK_NUMBERS
};

enum { GROUP_READ_BYTES, GROUP_WRITE_BYTES, GROUP_READS, GROUP_WRITES, KERNTABLES_GROUP_VALUES, KERNTABLES_GROUP_ALL = 15 };

static bool kerntables_refuse(kernrows *rows) {
    rows->broken = true;
    return false;
}

static bool kerntables_next_line(kernrows *rows, core_str_t *line) {
    if (rows->broken || rows->rest.len == 0u) {
        return false;
    }
    if (!core_str_split_once(rows->rest, core_str_from_cstr("\n"), line, &rows->rest)) {
        *line = (core_str_t){NULL, 0};
        rows->rest = *line;
        return kerntables_refuse(rows);
    }
    return true;
}

static core_str_t kerntables_after(core_str_t text, size_t count) {
    return (core_str_t){text.ptr + count, text.len - count};
}

static bool kerntables_take_field(core_str_t *rest, core_str_t *field) {
    size_t length = 0;
    while (rest->len > 0u && rest->ptr[0] == ' ') {
        *rest = kerntables_after(*rest, 1u);
    }
    while (length < rest->len && rest->ptr[length] != ' ') {
        length++;
    }
    *field = (core_str_t){rest->ptr, length};
    *rest = kerntables_after(*rest, length);
    return length > 0u;
}

static bool kerntables_take_numbers(core_str_t *rest, uint64_t *numbers, size_t count) {
    for (size_t index = 0; index < count; index++) {
        core_str_t field;
        if (!kerntables_take_field(rest, &field) || !core_parse_u64(field, &numbers[index])) {
            return false;
        }
    }
    return true;
}

static bool kerntables_at_end(core_str_t rest) {
    core_str_t field;
    return !kerntables_take_field(&rest, &field);
}

static bool kerntables_narrow(uint64_t number, uint32_t *into) {
    if (number > UINT32_MAX) {
        return false;
    }
    *into = number & UINT32_MAX;
    return true;
}

static bool kerntables_parse_u32(core_str_t field, uint32_t *into) {
    uint64_t number = 0;
    return core_parse_u64(field, &number) && kerntables_narrow(number, into);
}

void kerntables_open(kernrows *rows, core_str_t text) {
    if (rows != NULL) {
        *rows = (kernrows){.rest = text, .broken = false};
    }
}

static bool kerntables_cpu_name(core_str_t name, kerncpu_row *row) {
    core_str_t number;
    if (!core_str_starts_with(name, core_str_from_cstr("cpu"))) {
        return false;
    }
    number = kerntables_after(name, sizeof "cpu" - 1u);
    row->all = number.len == 0u;
    return row->all || kerntables_parse_u32(number, &row->cpu);
}

static bool kerntables_cpu_line(kernrows *rows, core_str_t *line, kerncpu_row *row) {
    core_str_t before = rows->rest;
    core_str_t name;
    if (!kerntables_next_line(rows, line)) {
        return false;
    }
    if (!kerntables_take_field(line, &name) || !kerntables_cpu_name(name, row)) {
        rows->rest = before;
        return false;
    }
    return true;
}

bool kerntables_cpu(kernrows *rows, kerncpu_row *row) {
    kerncpu_row parsed = {0};
    core_str_t line;
    if (rows == NULL || row == NULL || !kerntables_cpu_line(rows, &line, &parsed)) {
        return false;
    }
    if (!kerntables_take_numbers(&line, parsed.ticks, KERNCPU_TICKS) || !kerntables_at_end(line)) {
        return kerntables_refuse(rows);
    }
    *row = parsed;
    return true;
}

static bool kerntables_disk_head(core_str_t *line, kerndisk_row *row) {
    core_str_t major;
    core_str_t minor;
    return kerntables_take_field(line, &major) && kerntables_parse_u32(major, &row->device.major)
        && kerntables_take_field(line, &minor) && kerntables_parse_u32(minor, &row->device.minor)
        && kerntables_take_field(line, &row->name);
}

static bool kerntables_disk_numbers(core_str_t line, kerndisk_row *row) {
    uint64_t numbers[KERNTABLES_DISK_NUMBERS];
    if (!kerntables_take_numbers(&line, numbers, KERNTABLES_DISK_NUMBERS)) {
        return false;
    }
    row->read_ops = numbers[DISK_READS];
    row->read_sectors = numbers[DISK_SECTORS_READ];
    row->write_ops = numbers[DISK_WRITES];
    row->write_sectors = numbers[DISK_SECTORS_WRITTEN];
    return kerntables_narrow(numbers[DISK_MS_READING], &row->read_ms) && kerntables_narrow(numbers[DISK_MS_WRITING], &row->write_ms)
        && kerntables_narrow(numbers[DISK_MS_BUSY], &row->busy_ms);
}

bool kerntables_disk(kernrows *rows, kerndisk_row *row) {
    kerndisk_row parsed = {0};
    core_str_t line;
    if (rows == NULL || row == NULL || !kerntables_next_line(rows, &line)) {
        return false;
    }
    if (!kerntables_disk_head(&line, &parsed) || !kerntables_disk_numbers(line, &parsed)) {
        return kerntables_refuse(rows);
    }
    *row = parsed;
    return true;
}

static bool kerntables_card_line(core_str_t line, kerncard_row *row) {
    uint64_t numbers[KERNTABLES_CARD_NUMBERS];
    core_str_t name;
    core_str_t rest;
    if (!core_str_split_once(line, core_str_from_cstr(":"), &name, &rest) || !kerntables_take_field(&name, &row->name)) {
        return false;
    }
    if (!kerntables_at_end(name) || !kerntables_take_numbers(&rest, numbers, KERNTABLES_CARD_NUMBERS)) {
        return false;
    }
    row->in_bytes = numbers[0];
    row->out_bytes = numbers[KERNTABLES_CARD_BYTES_OUT];
    return kerntables_at_end(rest);
}

static bool kerntables_card_heading(core_str_t line) {
    return core_str_find(line, core_str_from_cstr("|")) != CORE_NPOS && core_str_find(line, core_str_from_cstr(":")) == CORE_NPOS;
}

bool kerntables_card(kernrows *rows, kerncard_row *row) {
    kerncard_row parsed = {0};
    core_str_t line;
    if (rows == NULL || row == NULL) {
        return false;
    }
    do {
        if (!kerntables_next_line(rows, &line)) {
            return false;
        }
    } while (kerntables_card_heading(line));
    if (!kerntables_card_line(line, &parsed)) {
        return kerntables_refuse(rows);
    }
    *row = parsed;
    return true;
}

static bool kerntables_group_device(core_str_t field, kerndevice *device) {
    core_str_t major;
    core_str_t minor;
    return core_str_split_once(field, core_str_from_cstr(":"), &major, &minor)
        && kerntables_parse_u32(major, &device->major) && kerntables_parse_u32(minor, &device->minor);
}

static bool kerntables_group_value(core_str_t field, uint64_t *values, uint32_t *seen) {
    static const char *const names[KERNTABLES_GROUP_VALUES] = {"rbytes", "wbytes", "rios", "wios"};
    core_str_t name;
    core_str_t number;
    if (!core_str_split_once(field, core_str_from_cstr("="), &name, &number) || name.len == 0u) {
        return false;
    }
    for (uint32_t index = 0; index < KERNTABLES_GROUP_VALUES; index++) {
        if (core_str_eq(name, core_str_from_cstr(names[index]))) {
            uint32_t bit = 1u << index;
            bool first = (*seen & bit) == 0u;
            *seen |= bit;
            return first && core_parse_u64(number, &values[index]);
        }
    }
    return true;
}

static bool kerntables_group_devices(core_str_t *line, kerndevice *device, core_str_t *field) {
    bool has_device = false;
    while (kerntables_take_field(line, field) && core_str_find(*field, core_str_from_cstr("=")) == CORE_NPOS) {
        if (!kerntables_group_device(*field, device)) {
            return false;
        }
        has_device = true;
    }
    return has_device;
}

static bool kerntables_group_fields(core_str_t line, kerngroup_row *row, uint32_t *seen) {
    uint64_t values[KERNTABLES_GROUP_VALUES] = {0};
    core_str_t field;
    bool more;
    if (!kerntables_group_devices(&line, &row->device, &field)) {
        return false;
    }
    more = field.len > 0u;
    while (more) {
        if (!kerntables_group_value(field, values, seen)) {
            return false;
        }
        more = kerntables_take_field(&line, &field);
    }
    row->read_bytes = values[GROUP_READ_BYTES];
    row->write_bytes = values[GROUP_WRITE_BYTES];
    row->read_ops = values[GROUP_READS];
    row->write_ops = values[GROUP_WRITES];
    return true;
}

bool kerntables_group(kernrows *rows, kerngroup_row *row) {
    kerngroup_row parsed = {0};
    core_str_t line;
    uint32_t seen = 0;
    if (rows == NULL || row == NULL) {
        return false;
    }
    while (seen == 0u) {
        if (!kerntables_next_line(rows, &line)) {
            return false;
        }
        if (!kerntables_group_fields(line, &parsed, &seen) || (seen != 0u && seen != KERNTABLES_GROUP_ALL)) {
            return kerntables_refuse(rows);
        }
    }
    *row = parsed;
    return true;
}
