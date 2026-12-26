#include "lib/fmt/designform/src/designform_internal.h"

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_hash(core_buf_t *into, const uint8_t hash[DESIGNFORM_HASH_BYTES]) {
    static const char signs[] = "0123456789abcdef";
    for (size_t place = 0; place < DESIGNFORM_HASH_BYTES; place++) {
        core_buf_put_char(into, signs[hash[place] >> 4]);
        core_buf_put_char(into, signs[hash[place] & 15u]);
    }
}

static bool put_choice(core_buf_t *into, uint32_t slot, designform_line *line) {
    const uint8_t *mark = designform_mark(line, slot);
    const char *word = designform_choice(slot, mark == NULL ? 1u : *mark);
    if (word == NULL) return false;
    core_buf_put_char(into, ' ');
    put_word(into, word);
    return true;
}

static bool span_valid(const designform_line *line, uint32_t slot, core_str_t text) {
    size_t fault = 0;
    if ((text.ptr == NULL && text.len > 0) || designform_bad_byte(text) < text.len) return false;
    return (slot < SLOT_TEXT ? designform_check_token(slot, text) : designform_check_rest(line, slot, text, &fault)) == DESIGNFORM_OK;
}

static bool put_span(core_buf_t *into, uint32_t slot, designform_line *line) {
    core_str_t text = *designform_span(line, slot);
    const char *stand_in = designform_stand_in(slot);
    if (text.len == 0 && stand_in != NULL) text = core_str_from_cstr(stand_in);
    else if (!span_valid(line, slot, text)) return false;
    if (text.len > 0) core_buf_put_char(into, ' ');
    core_buf_put_str(into, text);
    return true;
}

static bool put_slot(core_buf_t *into, uint32_t slot, designform_line *line) {
    if (slot > SLOT_BYTES) return put_choice(into, slot, line);
    if (slot < SLOT_HASH) return put_span(into, slot, line);
    core_buf_put_char(into, ' ');
    if (slot == SLOT_HASH) put_hash(into, line->hash);
    else core_buf_put_u64(into, line->bytes);
    return true;
}

static bool put_line(core_buf_t *into, const designform_line *from) {
    designform_line line = *from;
    const designform_row *row = &designform_rows[line.word];
    put_word(into, row->word);
    for (size_t place = 0; place < DESIGNFORM_SLOTS && row->slots[place] != SLOT_END; place++) {
        if (!put_slot(into, row->slots[place], &line)) return false;
    }
    core_buf_put_char(into, '\n');
    return true;
}

static bool put_example(core_buf_t *into, const designform *form, const designform_line *example, uint32_t *written) {
    for (uint32_t word = DESIGNFORM_GIVEN; word <= DESIGNFORM_NEVER; word++) {
        const designform_line *event = designform_example_event(form, example);
        for (; event != NULL; event = designform_example_event(form, event)) {
            if (event->word != word) continue;
            if (!put_line(into, event)) return false;
            (*written)++;
        }
    }
    return true;
}

static bool put_word_lines(core_buf_t *into, const designform *form, uint32_t word, uint32_t *written) {
    for (uint32_t place = 0; place < form->count; place++) {
        const designform_line *line = &form->lines[place];
        if (line->word != word) continue;
        if (!put_line(into, line)) return false;
        if (word == DESIGNFORM_EXAMPLE && !put_example(into, form, line, written)) return false;
        (*written)++;
    }
    return true;
}

static bool put_lines(core_buf_t *into, const designform *form) {
    uint32_t written = 0;
    for (uint32_t word = 0; word < DESIGNFORM_WORDS; word++) {
        if (!designform_fits_kind(&designform_rows[word], form->kind) || designform_is_example_event(word)) continue;
        if (!put_word_lines(into, form, word, &written)) return false;
    }
    return written == form->count;
}

bool designform_write(const designform *form, core_buf_t *into) {
    if (form == NULL || into == NULL || core_buf_overflow(into)) return false;
    if (form->kind <= DESIGNFORM_NO_KIND || form->kind >= DESIGNFORM_KINDS || form->count > DESIGNFORM_LINES) return false;
    core_buf_t before = *into;
    put_word(into, "form 1\nkind ");
    put_word(into, designform_kind_words[form->kind]);
    core_buf_put_char(into, '\n');
    if (put_lines(into, form) && !core_buf_overflow(into)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}
