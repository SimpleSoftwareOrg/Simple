#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/venue/feedback/requests/src/requests_glue.h"

static bool requests_is_forbidden(uint8_t letter, bool breaks_allowed) {
    if (breaks_allowed && (letter == '\t' || letter == '\n')) return false;
    return core_ascii_control(letter);
}

bool requests_text_ok(core_str_t text, bool breaks_allowed) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t length;
        if (requests_is_forbidden(bytes[place], breaks_allowed)) return false;
        length = json_utf8_seq_len(bytes + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

requests_problem requests_text_problem(core_str_t text, uint8_t field) {
    bool breaks_allowed = field == FEEDBACK_FIELD_BODY || field == FEEDBACK_FIELD_COMMENT;
    if (requests_text_ok(text, breaks_allowed)) return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
    return requests_problem_of(FEEDBACK_REJECT_BAD_TEXT, field);
}
