#include "lib/fmt/findingform/src/findingform_rules.h"

enum {
    DECIMAL_BASE = 10,
    TAIL_ROOM = 64,
    SHORT_HEADER_MAX = sizeof "A reader found 64 things that must be repaired in this change:\n" - 1u,
    SHORT_LINE_MAX = sizeof "1. " - 1u + FINDINGFORM_PATH_MAX + sizeof " line 4294967295: " - 1u + FINDINGFORM_WHY_MAX + 1u,
    SHORT_TAIL_MAX = sizeof "63 more are in the whole reading, and 63 notes.\n" - 1u
};

_Static_assert(SHORT_HEADER_MAX + SHORT_LINE_MAX + SHORT_TAIL_MAX <= FINDINGFORM_SHORT_BYTES, "first finding always fits");

static size_t digits_of(uint32_t value) {
    size_t count = 1u;
    while (value >= DECIMAL_BASE) {
        value /= DECIMAL_BASE;
        count++;
    }
    return count;
}

static void count_weights(const findingform *form, uint32_t *musts, uint32_t *notes) {
    *musts = 0u;
    *notes = 0u;
    for (uint32_t place = 0; place < form->count; place++) {
        if (form->finding[place].weight == FINDINGFORM_MUST) (*musts)++;
        else if (form->finding[place].weight == FINDINGFORM_NOTE) (*notes)++;
    }
}

static void put_header(core_buf_t *into, uint32_t musts) {
    core_buf_put_str(into, core_str_from_cstr("A reader found "));
    core_buf_put_u64(into, musts);
    core_buf_put_str(into, core_str_from_cstr(musts == 1u ? " thing that must be repaired in this change:\n"
                                                          : " things that must be repaired in this change:\n"));
}

static void put_notes(core_buf_t *into, uint32_t notes) {
    core_buf_put_u64(into, notes);
    core_buf_put_str(into, core_str_from_cstr(notes == 1u ? " note" : " notes"));
}

static void put_tail(core_buf_t *into, uint32_t more, uint32_t notes) {
    if (more == 0u && notes == 0u) return;
    if (more == 0u) {
        core_buf_put_str(into, core_str_from_cstr("The whole reading has "));
        put_notes(into, notes);
        core_buf_put_str(into, core_str_from_cstr(" more.\n"));
        return;
    }
    core_buf_put_u64(into, more);
    core_buf_put_str(into, core_str_from_cstr(" more are in the whole reading"));
    if (notes > 0u) {
        core_buf_put_str(into, core_str_from_cstr(", and "));
        put_notes(into, notes);
    }
    core_buf_put_str(into, core_str_from_cstr(".\n"));
}

static size_t tail_bytes(uint32_t more, uint32_t notes) {
    char scratch[TAIL_ROOM];
    core_buf_t buffer;
    (void)core_buf_init(&buffer, scratch, sizeof scratch);
    put_tail(&buffer, more, notes);
    return core_buf_len(&buffer);
}

static size_t finding_bytes(uint32_t number, const findingform_finding *finding) {
    size_t length = digits_of(number) + sizeof ". " - 1u + sizeof ": " - 1u + finding->why.len + 1u;
    if (findingform_is(finding->path, "-")) return length + sizeof "Not in a file" - 1u;
    length += finding->path.len;
    if (finding->place > 0u) length += sizeof " line " - 1u + digits_of(finding->place);
    return length;
}

static void put_finding(core_buf_t *into, uint32_t number, const findingform_finding *finding) {
    core_buf_put_u64(into, number);
    core_buf_put_str(into, core_str_from_cstr(". "));
    if (findingform_is(finding->path, "-")) {
        core_buf_put_str(into, core_str_from_cstr("Not in a file"));
    } else {
        core_buf_put_str(into, finding->path);
        if (finding->place > 0u) {
            core_buf_put_str(into, core_str_from_cstr(" line "));
            core_buf_put_u64(into, finding->place);
        }
    }
    core_buf_put_str(into, core_str_from_cstr(": "));
    core_buf_put_str(into, finding->why);
    core_buf_put_char(into, '\n');
}

static bool write_short(const findingform *form, core_buf_t *into, uint32_t musts, uint32_t notes) {
    size_t start = core_buf_len(into);
    uint32_t shown = 0u;
    put_header(into, musts);
    for (uint32_t place = 0; place < form->count; place++) {
        const findingform_finding *finding = &form->finding[place];
        if (finding->weight != FINDINGFORM_MUST) continue;
        size_t used = core_buf_len(into) - start;
        size_t needed = finding_bytes(shown + 1u, finding) + tail_bytes(musts - shown - 1u, notes);
        if (needed > FINDINGFORM_SHORT_BYTES || used > FINDINGFORM_SHORT_BYTES - needed) break;
        shown++;
        put_finding(into, shown, finding);
    }
    put_tail(into, musts - shown, notes);
    return !core_buf_overflow(into) && core_buf_len(into) - start <= FINDINGFORM_SHORT_BYTES;
}

bool findingform_short(const findingform *form, core_buf_t *into) {
    core_buf_t before = *into;
    uint32_t musts = 0u;
    uint32_t notes = 0u;
    if (!form->whole || form->verdict != FINDINGFORM_REPAIR || form->count > FINDINGFORM_MAX || core_buf_overflow(into)) return false;
    count_weights(form, &musts, &notes);
    if (musts > 0u && write_short(form, into, musts, notes)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}
