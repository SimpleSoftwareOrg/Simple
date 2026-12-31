#include "lib/fmt/findingform/tests/findingformkit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

enum { FINDINGFORMKIT_BASE_SECOND = 0x1d, FINDINGFORMKIT_PATCH_SECOND = 0x1c };

static findingform kit_seen;

void findingformkit_pair(uint8_t *bytes, size_t count, uint32_t first, uint32_t second) {
    for (size_t place = 0; place < count; place++) bytes[place] = testfit_low_u8(place % 2u == 0u ? first : second);
}

void findingformkit_change(findingform_change *change) {
    findingformkit_pair(change->base, sizeof change->base, FINDINGFORMKIT_BASE_FIRST, FINDINGFORMKIT_BASE_SECOND);
    findingformkit_pair(change->patch, sizeof change->patch, FINDINGFORMKIT_PATCH_FIRST, FINDINGFORMKIT_PATCH_SECOND);
}

void findingformkit_sample(findingform *form) {
    memset(form, 0, sizeof *form);
    findingformkit_pair(form->base, sizeof form->base, FINDINGFORMKIT_BASE_FIRST, FINDINGFORMKIT_BASE_SECOND);
    findingformkit_pair(form->patch, sizeof form->patch, FINDINGFORMKIT_PATCH_FIRST, FINDINGFORMKIT_PATCH_SECOND);
    form->verdict = FINDINGFORM_REPAIR;
    form->count = 2u;
    form->finding[0] = (findingform_finding){
        .path = core_str_from_cstr("lib/door/entry.c"),
        .why = core_str_from_cstr("A ticket that was used gets in a second time after a restart."),
        .place = 12u,
        .weight = FINDINGFORM_MUST,
    };
    form->finding[1] = (findingform_finding){
        .path = core_str_from_cstr("lib/door/README.md"),
        .why = core_str_from_cstr("The limit of 64 tickets is not named."),
        .place = 0u,
        .weight = FINDINGFORM_NOTE,
    };
}

core_str_t findingformkit_write(findingformkit_text *text, const findingform *form) {
    bool ok = core_buf_init(&text->into, text->bytes, sizeof text->bytes) && findingform_write(form, &text->into) == FINDINGFORM_FINE;
    return ok ? core_buf_str(&text->into) : (core_str_t){NULL, 0};
}

core_str_t findingformkit_with(findingformkit_text *text, core_str_t written, const char *old, const char *fresh) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(written, core_str_from_cstr(old), &head, &tail)) return (core_str_t){NULL, 0};
    CORE_BUF_START(&text->into, text->bytes);
    core_buf_put_str(&text->into, head);
    core_buf_put_str(&text->into, core_str_from_cstr(fresh));
    core_buf_put_str(&text->into, tail);
    return core_buf_str(&text->into);
}

findingform_answer findingformkit_judge(const findingform *form) {
    findingform_change change;
    findingformkit_change(&change);
    return findingform_judge(form, &change);
}

bool findingformkit_refused(core_str_t text, findingform_reason reason, uint32_t line) {
    static const findingform zeros;
    findingform_refusal refusal = {FINDINGFORM_FINE, 0};
    memset(&kit_seen, 1, sizeof kit_seen);
    if (findingform_read(text, &kit_seen, &refusal) || memcmp(&kit_seen, &zeros, sizeof zeros) != 0) return false;
    return refusal.reason == reason && refusal.line == line && findingformkit_judge(&kit_seen) == FINDINGFORM_DID_NOT_SAY;
}
