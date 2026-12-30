#include <string.h>

#include "lib/fmt/pushoffer/src/pushoffer_parts.h"

enum {
    SECOND_ID_START = 41,
    NAME_START = 82,
    COMMAND_MIN_BYTES = 83,
    COMMAND_MAX_BYTES = 337,
    SPACE_BYTE = 0x20,
    DEL_BYTE = 0x7F
};

static core_str_t cut_line_feed(core_str_t text) {
    if (text.len > 0 && text.ptr[text.len - 1] == '\n') {
        text.len--;
    }
    return text;
}

static bool lower_hex(const char *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        bool digit = byte >= '0' && byte <= '9';
        bool letter = byte >= 'a' && byte <= 'f';
        if (!digit && !letter) {
            return false;
        }
    }
    return true;
}

static bool name_bytes_fine(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte <= SPACE_BYTE || byte == DEL_BYTE) {
            return false;
        }
    }
    return true;
}

static void note_ability(pushoffer_reader *reader, core_str_t word) {
    if (core_str_eq(word, core_str_from_cstr("push-options"))) {
        reader->push_options = true;
    } else if (core_str_eq(word, core_str_from_cstr("atomic"))) {
        reader->atomic = true;
    }
}

static void read_abilities(pushoffer_reader *reader, core_str_t tail) {
    core_str_t space = {" ", 1};
    core_str_t word = {NULL, 0};
    core_str_t rest = {NULL, 0};
    while (core_str_split_once(tail, space, &word, &rest)) {
        note_ability(reader, word);
        tail = rest;
    }
    note_ability(reader, tail);
}

static void read_version(pushoffer_reader *reader) {
    core_str_t text;
    core_str_t head;
    core_str_t tail;
    if (reader->version_seen || reader->packet_length > PUSHOFFER_KEPT_BYTES) {
        pushoffer_break(reader, PUSHOFFER_BAD_VERSION);
        return;
    }
    text = cut_line_feed((core_str_t){reader->kept, reader->packet_length});
    if (!core_str_split_once(text, (core_str_t){"\0", 1}, &head, &tail)) {
        head = text;
        tail = (core_str_t){NULL, 0};
    }
    if (!core_str_eq(head, core_str_from_cstr("version=1"))) {
        pushoffer_break(reader, PUSHOFFER_BAD_VERSION);
        return;
    }
    reader->version_seen = true;
    read_abilities(reader, tail);
}

static bool command_ids_fine(core_str_t text) {
    if (text.len < COMMAND_MIN_BYTES) {
        return false;
    }
    if (text.ptr[PUSHOFFER_ID_BYTES] != ' ' || text.ptr[SECOND_ID_START + PUSHOFFER_ID_BYTES] != ' ') {
        return false;
    }
    return lower_hex(text.ptr, PUSHOFFER_ID_BYTES) && lower_hex(text.ptr + SECOND_ID_START, PUSHOFFER_ID_BYTES);
}

static void keep_command(pushoffer_reader *reader, core_str_t text) {
    if (reader->command_count < PUSHOFFER_COMMANDS) {
        pushoffer_command *slot = &reader->commands[reader->command_count];
        uint32_t text_length = text.len == reader->packet_length ? reader->packet_length : reader->packet_length - 1u;
        uint32_t name_length = text_length - NAME_START;
        slot->name_length = name_length;
        memcpy(slot->old_id, text.ptr, PUSHOFFER_ID_BYTES);
        memcpy(slot->new_id, text.ptr + SECOND_ID_START, PUSHOFFER_ID_BYTES);
        memcpy(slot->name, text.ptr + NAME_START, name_length);
    }
    if (reader->command_count <= PUSHOFFER_COMMANDS) {
        reader->command_count++;
    }
}

static void read_command(pushoffer_reader *reader) {
    core_str_t text;
    if (reader->packet_length > PUSHOFFER_KEPT_BYTES) {
        pushoffer_break(reader, PUSHOFFER_NAME_TOO_LONG);
        return;
    }
    text = cut_line_feed((core_str_t){reader->kept, reader->packet_length});
    if (text.len > COMMAND_MAX_BYTES) {
        pushoffer_break(reader, PUSHOFFER_NAME_TOO_LONG);
        return;
    }
    if (!command_ids_fine(text) || !name_bytes_fine((core_str_t){text.ptr + NAME_START, text.len - NAME_START})) {
        pushoffer_break(reader, PUSHOFFER_BAD_COMMAND);
        return;
    }
    keep_command(reader, text);
}

static void read_option(pushoffer_reader *reader) {
    bool too_long = reader->packet_length > PUSHOFFER_OPTION_BYTES;
    if (too_long) {
        reader->option_too_long = true;
    }
    if (reader->option_count < PUSHOFFER_OPTIONS) {
        pushoffer_option *slot = &reader->options[reader->option_count];
        slot->length = too_long ? 0u : reader->packet_length;
        if (slot->length > 0) {
            memcpy(slot->bytes, reader->kept, slot->length);
        }
    }
    if (reader->option_count <= PUSHOFFER_OPTIONS) {
        reader->option_count++;
    }
}

void pushoffer_end_packet(pushoffer_reader *reader) {
    if (reader->state == PUSHOFFER_HELLO) {
        read_version(reader);
    } else if (reader->state == PUSHOFFER_READS_COMMANDS) {
        read_command(reader);
    } else if (reader->state == PUSHOFFER_READS_OPTIONS) {
        read_option(reader);
    }
}

void pushoffer_end_section(pushoffer_reader *reader) {
    if (reader->state == PUSHOFFER_HELLO) {
        if (!reader->version_seen) {
            pushoffer_break(reader, PUSHOFFER_BAD_VERSION);
        } else {
            reader->state = PUSHOFFER_READS_COMMANDS;
        }
    } else if (reader->state == PUSHOFFER_READS_COMMANDS) {
        if (reader->command_count == 0) {
            pushoffer_break(reader, PUSHOFFER_NO_COMMAND);
        } else {
            reader->state = reader->push_options ? PUSHOFFER_READS_OPTIONS : PUSHOFFER_WHOLE;
        }
    } else if (reader->state == PUSHOFFER_READS_OPTIONS) {
        reader->state = PUSHOFFER_WHOLE;
    }
}
