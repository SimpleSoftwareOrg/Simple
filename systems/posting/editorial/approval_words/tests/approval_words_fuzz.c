#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"

enum { WHY = 0, FORM = 1, FLAGS = 2, ZONE = 3, FOUND = 7, HAS_ZONE = 1, IS_COMPOSED = 2 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static posting_content_state content;
    static posting_content_approval found;
    static char room[APPROVAL_WORDS_MAX];
    static uint8_t input[FOUND + sizeof found];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    approval_words_case item = {.lead = "not sent: ", .content = &content, .found = &found};
    memset(input, 0, sizeof input);
    if (size > 0) memcpy(input, data, size < sizeof input ? size : sizeof input);
    memcpy(&found, input + FOUND, sizeof found);
    if (found.approved.len > POSTING_BUTTON_ADDRESS_MAX) found.approved.len = POSTING_BUTTON_ADDRESS_MAX;
    if (found.current.len > POSTING_BUTTON_ADDRESS_MAX) found.current.len = POSTING_BUTTON_ADDRESS_MAX;
    content.has_zone = (input[FLAGS] & HAS_ZONE) != 0;
    memcpy(&content.zone.std_offset_s, input + ZONE, sizeof content.zone.std_offset_s);
    content.zone.std_offset_s %= 50400;
    item.why = input[WHY];
    item.form = input[FORM];
    item.composed = (input[FLAGS] & IS_COMPOSED) != 0;
    approval_words_say(&buf, &item);
    if (buf.overflow || buf.used > sizeof room) __builtin_trap();
    return 0;
}
