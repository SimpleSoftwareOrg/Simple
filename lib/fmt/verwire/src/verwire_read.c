#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/verwire/src/verwire_internal.h"

static verwire_taken ended(verwire_reason reason) {
    return (verwire_taken){VERWIRE_ENDED, reason, 0};
}

static verwire_taken more(uint32_t length, bool cut) {
    return cut ? ended(VERWIRE_CUT) : (verwire_taken){VERWIRE_MORE, VERWIRE_OK, length};
}

static verwire_reason judge_head(const uint8_t *bytes, const verwire_head *head) {
    const verwire_row *row = verwire_row_of(head->type);
    if (verwire_crc32c(bytes, offsetof(verwire_head, head_sum)) != head->head_sum) return VERWIRE_BAD_SUM;
    if (head->length > VERWIRE_MOST_BYTES) return VERWIRE_TOO_LONG;
    if (row == NULL) return VERWIRE_UNKNOWN_TYPE;
    uint32_t bare = VERWIRE_HEAD_BYTES + row->fixed;
    if (head->length < bare + row->least || head->length > bare + row->most) return VERWIRE_BAD_LENGTH;
    if (head->zero != 0) return VERWIRE_BAD_VALUE;
    return (head->number != 0) == row->numbered ? VERWIRE_OK : VERWIRE_BAD_NUMBER;
}

static bool take_body(const uint8_t *body, const verwire_head *head, verwire_message *message) {
    const verwire_row *row = verwire_row_of(head->type);
    uint32_t tail_bytes = head->length - VERWIRE_HEAD_BYTES - row->fixed;
    message->type = head->type;
    message->number = head->number;
    memcpy((uint8_t *)&message->body + row->offset, body, row->fixed);
    message->tail = tail_bytes > 0 ? body + row->fixed : NULL;
    message->tail_bytes = tail_bytes;
    if (verwire_values_ok(message)) return true;
    memset(message, 0, sizeof *message);
    return false;
}

verwire_taken verwire_read(const uint8_t *bytes, size_t length, bool closed, verwire_message *message) {
    verwire_head head;
    if (message == NULL) return ended(VERWIRE_BAD_ARGUMENT);
    memset(message, 0, sizeof *message);
    if (bytes == NULL && length > 0) return ended(VERWIRE_BAD_ARGUMENT);
    if (length < sizeof head) return more(sizeof head, closed && length > 0);
    memcpy(&head, bytes, sizeof head);
    verwire_reason reason = judge_head(bytes, &head);
    if (reason != VERWIRE_OK) return ended(reason);
    if (length < head.length) return more(head.length, closed);
    if (verwire_crc32c(bytes + sizeof head, head.length - sizeof head) != head.body_sum) return ended(VERWIRE_BAD_SUM);
    if (!take_body(bytes + sizeof head, &head, message)) return ended(VERWIRE_BAD_VALUE);
    return (verwire_taken){VERWIRE_READ, VERWIRE_OK, head.length};
}
