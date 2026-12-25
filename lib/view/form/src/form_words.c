#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_text.h"

enum { CYRILLIC_LEAD_FIRST = 0xD0, CYRILLIC_LEAD_LAST = 0xD4, CYRILLIC_BYTES = 2 };

typedef struct form_copy {
    core_buf_t *out;
    size_t length;
    uint32_t limit;
    bool lines_kept;
} form_copy;

static void copy_bytes(form_copy *copy, const char *bytes, size_t count) {
    if (copy->length + count <= copy->limit) core_buf_put(copy->out, bytes, count);
    copy->length += count;
}

static void copy_unit(form_copy *copy, core_str_t text, size_t place, form_unit unit) {
    if (unit.sign == FORM_SIGN_KEPT) copy_bytes(copy, text.ptr + place, unit.bytes);
    if (unit.sign == FORM_SIGN_SPACE && unit.bytes == 1) copy_bytes(copy, " ", 1);
    if (unit.sign == FORM_SIGN_SPACE && unit.bytes > 1) copy_bytes(copy, text.ptr + place, unit.bytes);
    if (unit.sign == FORM_SIGN_BREAK) copy_bytes(copy, copy->lines_kept ? "\n" : " ", 1);
}

static bool return_before_newline(core_str_t text, size_t place) {
    return text.ptr[place] == '\r' && place + 1 < text.len && text.ptr[place + 1] == '\n';
}

static void copy_all(form_copy *copy, core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        form_unit unit = form_unit_at(text, place);
        if (!return_before_newline(text, place)) copy_unit(copy, text, place, unit);
        place += unit.bytes;
    }
}

static bool has_cyrillic(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        unsigned char lead = (unsigned char)text.ptr[place];
        if (lead >= CYRILLIC_LEAD_FIRST && lead <= CYRILLIC_LEAD_LAST) return true;
    }
    return false;
}

static form_rc words_too_long(form_sentence *said, size_t over, bool cyrillic) {
    core_buf_t line;
    size_t letters = cyrillic ? (over + CYRILLIC_BYTES - 1) / CYRILLIC_BYTES : over;
    form_say_start(said, &line);
    form_say_text(&line, "Too long: take out about ");
    form_say_u64(&line, letters);
    form_say_text(&line, letters == 1 ? " letter." : " letters.");
    return FORM_FAULT;
}

form_rc form_read_words(core_str_t typed, const form_words_rule *rule, core_buf_t *clean, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    form_copy copy = {.out = clean, .limit = rule->byte_limit, .lines_kept = rule->lines_kept};
    form_rc opened = form_open(typed, rule->required, &bare, said);
    if (opened != FORM_READ) return opened;
    copy_all(&copy, bare);
    if (copy.length > rule->byte_limit) return words_too_long(said, copy.length - rule->byte_limit, has_cyrillic(bare));
    if (core_buf_overflow(clean)) return words_too_long(said, copy.length, has_cyrillic(bare));
    return FORM_READ;
}
