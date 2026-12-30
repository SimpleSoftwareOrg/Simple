#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/verwire/src/verwire_internal.h"

static bool number_ok(const verwire_message *message) {
    return (message->number != 0) == verwire_row_of(message->type)->numbered;
}

static void put_body(const verwire_message *message, uint8_t *into) {
    const verwire_row *row = verwire_row_of(message->type);
    memcpy(into, (const uint8_t *)&message->body + row->offset, row->fixed);
    if (message->tail_bytes > 0) {
        memcpy(into + row->fixed, message->tail, message->tail_bytes);
    }
}

uint32_t verwire_write(const verwire_message *message, uint8_t *into, uint32_t room) {
    if (message == NULL || into == NULL) return 0;
    uint32_t length = verwire_bytes(message->type, message->tail_bytes);
    if (length == 0 || length > room) return 0;
    if (!number_ok(message) || !verwire_values_ok(message)) return 0;
    verwire_head head = {.length = length, .type = message->type & UINT16_MAX, .number = message->number};
    put_body(message, into + sizeof head);
    head.body_sum = verwire_crc32c(into + sizeof head, length - sizeof head);
    memcpy(into, &head, sizeof head);
    head.head_sum = verwire_crc32c(into, offsetof(verwire_head, head_sum));
    memcpy(into, &head, sizeof head);
    return length;
}
