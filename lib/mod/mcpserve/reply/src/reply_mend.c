#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/mod/mcpserve/reply/src/reply_internal.h"

uint32_t reply_mend(char *text, size_t bytes) {
    uint32_t replaced = 0;
    size_t place = 0;
    while (place < bytes) {
        size_t length = json_utf8_seq_len((const unsigned char *)text + place, bytes - place);
        if (length == 0u) {
            text[place] = '?';
            replaced++;
            length = 1;
        }
        place += length;
    }
    return replaced;
}

bool reply_note_mended(const reply_work *work, const mcpserve_pending *pending, uint32_t replaced) {
    const mcpserve_answer_mended event = {pending->conn, replaced, pending->family, pending->action};
    return replaced == 0u || reply_emit_answer_mended(work->out, &event);
}
