#include "lib/fmt/pushoffer/pushoffer.h"

enum { PACKET_HEAD = 4, HEX_SHIFT_FIRST = 12, HEX_SHIFT_SECOND = 8, HEX_SHIFT_THIRD = 4, HEX_MASK = 15 };
enum { MIN_REAL_NAME = 6, SPACE_BYTE = 0x20, DEL_BYTE = 0x7F };

static void put_packet(core_buf_t *into, const core_str_t *parts, uint32_t count) {
    static const char hex[] = "0123456789abcdef";
    size_t length = PACKET_HEAD;
    for (uint32_t index = 0; index < count; index++) {
        length += parts[index].len;
    }
    core_buf_put_char(into, hex[(length >> HEX_SHIFT_FIRST) & HEX_MASK]);
    core_buf_put_char(into, hex[(length >> HEX_SHIFT_SECOND) & HEX_MASK]);
    core_buf_put_char(into, hex[(length >> HEX_SHIFT_THIRD) & HEX_MASK]);
    core_buf_put_char(into, hex[length & HEX_MASK]);
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(into, parts[index]);
    }
}

static bool finish_write(core_buf_t *into, size_t start) {
    if (core_buf_overflow(into)) {
        core_buf_truncate(into, start);
        return false;
    }
    return true;
}

static bool real_name_fine(core_str_t name) {
    if (name.len < MIN_REAL_NAME || name.len > PUSHOFFER_NAME_BYTES || name.ptr == NULL) {
        return false;
    }
    if (!core_str_starts_with(name, core_str_from_cstr("refs/"))) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte <= SPACE_BYTE || byte == DEL_BYTE) {
            return false;
        }
    }
    return true;
}

static bool real_id_fine(core_str_t commit) {
    bool nonzero = false;
    if (commit.len != PUSHOFFER_ID_BYTES || commit.ptr == NULL) {
        return false;
    }
    for (size_t index = 0; index < PUSHOFFER_ID_BYTES; index++) {
        unsigned char byte = (unsigned char)commit.ptr[index];
        bool digit = byte >= '0' && byte <= '9';
        bool letter = byte >= 'a' && byte <= 'f';
        if (!digit && !letter) {
            return false;
        }
        if (byte != '0') {
            nonzero = true;
        }
    }
    return nonzero;
}

static bool reason_fine(core_str_t reason) {
    if (reason.len == 0 || reason.len > PUSHOFFER_REASON_BYTES || reason.ptr == NULL) {
        return false;
    }
    for (size_t index = 0; index < reason.len; index++) {
        unsigned char byte = (unsigned char)reason.ptr[index];
        if (byte < SPACE_BYTE || byte == DEL_BYTE) {
            return false;
        }
    }
    return true;
}

bool pushoffer_greet(const pushoffer_reader *reader, core_buf_t *into) {
    size_t start;
    core_str_t parts[2];
    uint32_t count = 1;
    if (reader == NULL || into == NULL || core_buf_overflow(into)) {
        return false;
    }
    if (reader->state < PUSHOFFER_READS_COMMANDS || reader->state > PUSHOFFER_WHOLE) {
        return false;
    }
    start = core_buf_len(into);
    parts[0] = (core_str_t){"version=1", sizeof "version=1" - 1u};
    if (reader->push_options) {
        parts[1] = (core_str_t){"\0push-options", sizeof "\0push-options" - 1u};
        count = sizeof parts / sizeof parts[0];
    }
    put_packet(into, parts, count);
    core_buf_put(into, "0000", PACKET_HEAD);
    return finish_write(into, start);
}

static void put_pair(core_buf_t *into, const char *label, core_str_t value) {
    core_str_t parts[2] = {core_str_from_cstr(label), value};
    put_packet(into, parts, sizeof parts / sizeof parts[0]);
}

bool pushoffer_take(const pushoffer_reader *reader, const pushoffer_place *place, core_buf_t *into) {
    pushoffer_offer offer;
    size_t start;
    if (reader == NULL || place == NULL || into == NULL || core_buf_overflow(into)) {
        return false;
    }
    if (pushoffer_judge(reader, &offer) != PUSHOFFER_FINE) {
        return false;
    }
    if (!real_name_fine(place->name) || !real_id_fine(place->commit)) {
        return false;
    }
    start = core_buf_len(into);
    put_pair(into, "ok ", offer.name);
    put_pair(into, "option refname ", place->name);
    put_pair(into, "option new-oid ", place->commit);
    core_buf_put(into, "0000", PACKET_HEAD);
    return finish_write(into, start);
}

static void put_refusal_line(core_buf_t *into, const pushoffer_command *command, core_str_t reason) {
    core_str_t parts[4] = {
        core_str_from_cstr("ng "),
        {command->name, command->name_length},
        {" ", 1},
        reason,
    };
    put_packet(into, parts, sizeof parts / sizeof parts[0]);
}

bool pushoffer_refuse(const pushoffer_reader *reader, core_str_t reason, core_buf_t *into) {
    size_t start;
    uint32_t limit;
    if (reader == NULL || into == NULL || core_buf_overflow(into)) {
        return false;
    }
    if (reader->state != PUSHOFFER_WHOLE || !reason_fine(reason)) {
        return false;
    }
    start = core_buf_len(into);
    limit = reader->command_count < PUSHOFFER_COMMANDS ? reader->command_count : PUSHOFFER_COMMANDS;
    for (uint32_t index = 0; index < limit; index++) {
        put_refusal_line(into, &reader->commands[index], reason);
    }
    core_buf_put(into, "0000", PACKET_HEAD);
    return finish_write(into, start);
}
