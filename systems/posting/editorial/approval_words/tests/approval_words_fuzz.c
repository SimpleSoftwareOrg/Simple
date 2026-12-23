#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static posting_content_state content;
    static posting_content_approval found;
    static char room[APPROVAL_WORDS_MAX];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    approval_words_case item = {.lead = "not sent: ", .content = &content, .found = &found};
    if (size < sizeof found + 8u) return 0;
    memcpy(&found, data, sizeof found);
    if (found.approved.len > POSTING_BUTTON_ADDRESS_MAX) found.approved.len = POSTING_BUTTON_ADDRESS_MAX;
    if (found.current.len > POSTING_BUTTON_ADDRESS_MAX) found.current.len = POSTING_BUTTON_ADDRESS_MAX;
    content.has_zone = data[sizeof found] & 1u;
    memcpy(&content.zone.std_offset_s, data + sizeof found + 1u, 4);
    content.zone.std_offset_s %= 50400;
    item.why = data[sizeof found + 5u];
    item.form = data[sizeof found + 6u];
    item.composed = data[sizeof found + 7u] & 1u;
    approval_words_say(&buf, &item);
    if (buf.overflow || buf.used > sizeof room) __builtin_trap();
    return 0;
}
