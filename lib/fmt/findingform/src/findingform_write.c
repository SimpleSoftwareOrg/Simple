#include <stddef.h>

#include "lib/fmt/findingform/src/findingform_rules.h"

static void put_word(core_buf_t *into, findingform_word word) {
    core_buf_put_str(into, core_str_from_cstr(findingform_words[word]));
    core_buf_put_char(into, ' ');
}

static void put_text(core_buf_t *into, core_str_t text, char after) {
    core_buf_put_str(into, text);
    core_buf_put_char(into, after);
}

static void put_hex(core_buf_t *into, const uint8_t *bytes, size_t count, char after) {
    static const char signs[] = "0123456789abcdef";
    for (size_t place = 0; place < count; place++) {
        core_buf_put_char(into, signs[bytes[place] >> 4u]);
        core_buf_put_char(into, signs[bytes[place] & 15u]);
    }
    core_buf_put_char(into, after);
}

static findingform_reason form_fits(const findingform *form) {
    bool head = findingform_nonzero(form->base, FINDINGFORM_BASE_BYTES) && findingform_nonzero(form->patch, FINDINGFORM_PATCH_BYTES);
    head = head && (form->verdict == FINDINGFORM_APPROVE || form->verdict == FINDINGFORM_REPAIR);
    if (!head) return FINDINGFORM_BAD_LINE;
    if (form->count > FINDINGFORM_MAX) return FINDINGFORM_TOO_MANY;
    for (uint32_t place = 0; place < form->count; place++) {
        findingform_reason reason = findingform_finding_fits(&form->finding[place]);
        if (reason != FINDINGFORM_FINE) return reason;
    }
    return findingform_contradiction(form) ? FINDINGFORM_CONTRADICTION : FINDINGFORM_FINE;
}

static void put_findings(core_buf_t *into, const findingform *form) {
    for (uint32_t place = 0; place < form->count; place++) {
        const findingform_finding *finding = &form->finding[place];
        put_word(into, finding->weight == FINDINGFORM_MUST ? FINDINGFORM_WORD_MUST : FINDINGFORM_WORD_NOTE);
        put_text(into, finding->path, ' ');
        core_buf_put_u64(into, finding->place);
        core_buf_put_char(into, ' ');
        put_text(into, finding->why, '\n');
    }
}

static findingform_reason put_form(core_buf_t *into, const findingform *form) {
    size_t before = core_buf_len(into);
    core_buf_put_str(into, core_str_from_cstr("reading 1\n"));
    put_word(into, FINDINGFORM_WORD_BASE);
    put_hex(into, form->base, FINDINGFORM_BASE_BYTES, '\n');
    put_word(into, FINDINGFORM_WORD_PATCH);
    put_hex(into, form->patch, FINDINGFORM_PATCH_BYTES, '\n');
    put_word(into, FINDINGFORM_WORD_VERDICT);
    put_text(into, core_str_from_cstr(findingform_verdicts[form->verdict]), '\n');
    put_findings(into, form);
    put_word(into, FINDINGFORM_WORD_END);
    core_buf_put_u64(into, form->count);
    core_buf_put_char(into, '\n');
    if (core_buf_overflow(into)) return FINDINGFORM_NO_ROOM;
    return core_buf_len(into) - before > FINDINGFORM_BYTES ? FINDINGFORM_TOO_LONG : FINDINGFORM_FINE;
}

findingform_reason findingform_write(const findingform *form, core_buf_t *into) {
    core_buf_t before = *into;
    findingform_reason reason = form_fits(form);
    if (reason == FINDINGFORM_FINE) reason = put_form(into, form);
    if (reason == FINDINGFORM_FINE) return reason;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return reason;
}
