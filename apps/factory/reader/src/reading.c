#include "apps/factory/reader/reading.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"

static bool take_digit(char letter, uint8_t *value) {
    const int digit = core_parse_hex_nibble(letter);
    if (digit < 0 || core_ascii_lower(letter) != letter) return false;
    *value = (*value * 16 + digit) & UINT8_MAX;
    return true;
}

static bool take_hash(core_str_t text, uint8_t *into, size_t bytes) {
    if (text.len != bytes * 2) return false;
    for (size_t index = 0; index < bytes; index++) {
        into[index] = 0;
        if (!take_digit(text.ptr[index * 2], &into[index]) || !take_digit(text.ptr[index * 2 + 1], &into[index])) return false;
    }
    return true;
}

static reading_code not_said(const findingform_refusal *refusal, core_buf_t *into) {
    core_buf_put_str(into, core_str_from_cstr("did not say: reason "));
    core_buf_put_u64(into, refusal->reason);
    core_buf_put_str(into, core_str_from_cstr(", line "));
    core_buf_put_u64(into, refusal->line);
    core_buf_put_char(into, '\n');
    return READING_NOT_SAID;
}

static reading_code judged(const findingform *form, const findingform_change *change, core_buf_t *into) {
    switch (findingform_judge(form, change)) {
        case FINDINGFORM_APPROVED:
            core_buf_put_str(into, core_str_from_cstr("approved\n"));
            return READING_APPROVED;
        case FINDINGFORM_MUST_REPAIR:
            return findingform_short(form, into) ? READING_MUST_REPAIR : READING_NOT_SAID;
        case FINDINGFORM_OTHER_CHANGE:
            core_buf_put_str(into, core_str_from_cstr("other change\n"));
            return READING_OTHER_CHANGE;
        case FINDINGFORM_DID_NOT_SAY:
        default:
            return READING_NOT_SAID;
    }
}

reading_code reading_answer(findingform *form, const reading_words *words, core_buf_t *into) {
    findingform_change change = {{0}, {0}};
    findingform_refusal refusal = {FINDINGFORM_FINE, 0};
    if (!take_hash(words->base, change.base, sizeof change.base)) return READING_WRONG_WORDS;
    if (!take_hash(words->patch, change.patch, sizeof change.patch)) return READING_WRONG_WORDS;
    if (!findingform_read(words->text, form, &refusal)) return not_said(&refusal, into);
    return judged(form, &change, into);
}
