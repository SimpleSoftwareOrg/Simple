#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/hex.h"
#include "lib/fmt/diskline/src/diskline_rules.h"

enum { DKLINE_NIBBLE_BITS = 4, DKLINE_NIBBLE_MASK = 15 };

static void dkline_put_hex16(core_buf_t *into, uint64_t value) {
    uint8_t bytes[sizeof value];
    char digits[sizeof bytes * CORE_HEX_SIGNS_OF_BYTE];
    core_store_be64(bytes, value);
    core_hex_write(digits, bytes, sizeof bytes);
    core_buf_put(into, digits, sizeof digits);
}

static void dkline_put_escaped(core_buf_t *into, uint8_t byte) {
    static const char hex_upper[] = "0123456789ABCDEF";
    char triple[] = {'%', hex_upper[byte >> DKLINE_NIBBLE_BITS], hex_upper[byte & DKLINE_NIBBLE_MASK]};
    core_buf_put(into, triple, sizeof triple);
}

static void dkline_put_name(core_buf_t *into, const diskline *line) {
    if (line->hidden == 1u) {
        core_buf_put_char(into, '-');
        return;
    }
    if (line->name_len == 1u && line->name[0] == '-') {
        core_buf_put_str(into, core_str_from_cstr("%2D"));
        return;
    }
    for (uint8_t index = 0; index < line->name_len; index++) {
        uint8_t byte = line->name[index];
        if (dkline_is_plain(byte)) {
            core_buf_put_char(into, (char)byte);
        } else {
            dkline_put_escaped(into, byte);
        }
    }
}

static void dkline_put_u64_space(core_buf_t *into, uint64_t value) {
    core_buf_put_u64(into, value);
    core_buf_put_char(into, ' ');
}

static void dkline_put_name_fields(core_buf_t *into, const diskline *line) {
    dkline_put_u64_space(into, line->hidden);
    dkline_put_u64_space(into, line->cut);
    dkline_put_name(into, line);
    core_buf_put_str(into, core_str_from_cstr(" .\n"));
}

static void dkline_put_found(core_buf_t *into, const diskline *line) {
    core_buf_put_str(into, core_str_from_cstr("dk1 N "));
    dkline_put_u64_space(into, line->root);
    dkline_put_hex16(into, line->number);
    core_buf_put_char(into, ' ');
    dkline_put_name_fields(into, line);
}

static void dkline_put_path(core_buf_t *into, const diskline *line) {
    for (uint8_t index = 0u; index < line->path_len; index++) {
        uint8_t byte = line->path[index];
        if (dkline_is_path_plain(byte)) {
            core_buf_put_char(into, (char)byte);
        } else {
            dkline_put_escaped(into, byte);
        }
    }
}

static void dkline_put_free(core_buf_t *into, const diskline *line) {
    core_buf_put_str(into, core_str_from_cstr("dk1 F "));
    dkline_put_u64_space(into, line->root);
    dkline_put_u64_space(into, line->state);
    dkline_put_u64_space(into, line->free_bytes);
    dkline_put_u64_space(into, line->size_bytes);
    dkline_put_u64_space(into, line->floor_bytes);
    dkline_put_path(into, line);
    core_buf_put_str(into, core_str_from_cstr(" .\n"));
}

static void dkline_put_size_tail(core_buf_t *into, const diskline *line) {
    dkline_put_u64_space(into, line->entries);
    dkline_put_u64_space(into, (uint64_t)line->newest_us);
    dkline_put_u64_space(into, line->took_ms);
    dkline_put_name_fields(into, line);
}

static void dkline_put_size(core_buf_t *into, const diskline *line) {
    core_buf_put_str(into, core_str_from_cstr("dk1 S "));
    dkline_put_u64_space(into, line->root);
    dkline_put_u64_space(into, line->state);
    dkline_put_hex16(into, line->number);
    core_buf_put_char(into, ' ');
    dkline_put_u64_space(into, line->bytes);
    dkline_put_u64_space(into, line->rebuild);
    dkline_put_size_tail(into, line);
}

static void dkline_put_gone_or_end(core_buf_t *into, const diskline *line) {
    if (line->kind == DISKLINE_GONE) {
        core_buf_put_str(into, core_str_from_cstr("dk1 G "));
        dkline_put_u64_space(into, line->root);
        dkline_put_hex16(into, line->number);
        core_buf_put_str(into, core_str_from_cstr(" .\n"));
        return;
    }
    core_buf_put_str(into, core_str_from_cstr("dk1 E "));
    dkline_put_u64_space(into, line->root);
    dkline_put_u64_space(into, line->folders);
    core_buf_put_u64(into, line->done);
    core_buf_put_str(into, core_str_from_cstr(" .\n"));
}

static void dkline_format(core_buf_t *stage, const diskline *line) {
    if (line->kind == DISKLINE_FREE) {
        dkline_put_free(stage, line);
    } else if (line->kind == DISKLINE_SIZE) {
        dkline_put_size(stage, line);
    } else if (line->kind == DISKLINE_FOUND) {
        dkline_put_found(stage, line);
    } else {
        dkline_put_gone_or_end(stage, line);
    }
}

static bool dkline_room_ok(const core_buf_t *into, size_t length) {
    if (into->overflow || into->cap == 0u || into->len >= into->cap) {
        return false;
    }
    return length <= into->cap - 1u - into->len;
}

bool diskline_write(core_buf_t *into, const diskline *line) {
    char scratch[DISKLINE_MAX + 1];
    core_buf_t stage;
    size_t length;
    if (into == NULL || line == NULL || !dkline_line_valid(line)) {
        return false;
    }
    if (!core_buf_init(&stage, scratch, sizeof scratch)) {
        return false;
    }
    dkline_format(&stage, line);
    length = core_buf_len(&stage);
    if (core_buf_overflow(&stage) || !dkline_room_ok(into, length)) {
        return false;
    }
    core_buf_put(into, scratch, length);
    return !core_buf_overflow(into);
}
