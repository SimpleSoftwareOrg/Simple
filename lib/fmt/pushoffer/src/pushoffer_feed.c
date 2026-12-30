#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/pushoffer/src/pushoffer_parts.h"

enum { PACKET_HEAD = 4, HEX_BASE = 16 };

void pushoffer_start(pushoffer_reader *reader) {
    if (reader != NULL) {
        memset(reader, 0, sizeof *reader);
    }
}

void pushoffer_break(pushoffer_reader *reader, pushoffer_fault fault) {
    reader->state = PUSHOFFER_BROKEN;
    reader->fault = fault;
}

static void finish_packet(pushoffer_reader *reader) {
    reader->head_length = 0;
    pushoffer_end_packet(reader);
}

static void begin_packet(pushoffer_reader *reader) {
    uint32_t length = reader->packet_left;
    reader->packet_length = 0;
    if (length == 0) {
        reader->head_length = 0;
        pushoffer_end_section(reader);
    } else if (length < PACKET_HEAD || length > PUSHOFFER_PACKET_BYTES) {
        pushoffer_break(reader, PUSHOFFER_BAD_LENGTH);
    } else {
        reader->packet_left = length - PACKET_HEAD;
        if (reader->packet_left == 0) {
            finish_packet(reader);
        }
    }
}

static void take_head(pushoffer_reader *reader, char byte) {
    int digit = core_parse_hex_nibble(byte);
    if (digit < 0) {
        pushoffer_break(reader, PUSHOFFER_BAD_LENGTH);
        return;
    }
    reader->packet_left = reader->packet_left * HEX_BASE + (uint32_t)digit;
    reader->head_length++;
    if (reader->head_length == PACKET_HEAD) {
        begin_packet(reader);
    }
}

static void take_byte(pushoffer_reader *reader, char byte) {
    if (reader->state == PUSHOFFER_WHOLE) {
        pushoffer_break(reader, PUSHOFFER_MORE_AFTER_END);
    } else if (reader->head_length < PACKET_HEAD) {
        take_head(reader, byte);
    } else {
        if (reader->packet_length < PUSHOFFER_KEPT_BYTES) {
            reader->kept[reader->packet_length] = byte;
        }
        reader->packet_length++;
        reader->packet_left--;
        if (reader->packet_left == 0) {
            finish_packet(reader);
        }
    }
}

pushoffer_state pushoffer_feed(pushoffer_reader *reader, core_str_t bytes) {
    if (reader == NULL) {
        return PUSHOFFER_BROKEN;
    }
    if (bytes.len == 0) {
        return reader->state;
    }
    if (bytes.ptr == NULL) {
        pushoffer_break(reader, PUSHOFFER_BAD_LENGTH);
        return reader->state;
    }
    for (size_t index = 0; index < bytes.len && reader->state != PUSHOFFER_BROKEN; index++) {
        take_byte(reader, bytes.ptr[index]);
    }
    return reader->state;
}
