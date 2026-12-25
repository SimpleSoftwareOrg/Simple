#include <string.h>

#include "lib/fmt/cardform/src/cardform_internal.h"

enum { USES_NUMBER = 1, USES_TEXT = 2, USES_QUOTE = 4 };

static const uint32_t type_uses[CARDFORM_TYPES] = {
    [CARDFORM_TYPE_NUMBER] = USES_NUMBER,
    [CARDFORM_TYPE_SMALL] = USES_NUMBER,
    [CARDFORM_TYPE_DECIMAL] = USES_TEXT,
    [CARDFORM_TYPE_TIME] = USES_TEXT,
    [CARDFORM_TYPE_TEXT] = USES_TEXT | USES_QUOTE,
    [CARDFORM_TYPE_PLAIN] = USES_TEXT,
    [CARDFORM_TYPE_RAW] = USES_TEXT | USES_QUOTE,
    [CARDFORM_TYPE_ROW] = USES_NUMBER | USES_TEXT | USES_QUOTE,
};

static bool text_sound(const cardform_line *line) {
    if (line->text.ptr == NULL && line->text.len > 0) return false;
    if (line->quote != 0) return line->text.len == 0;
    return core_str_find(line->text, core_str_from_cstr("\n")) == CORE_NPOS && !cardform_claims_quote(line->text);
}

static bool line_sound(const cardform_line *line) {
    if (line->field >= CARDFORM_FIELDS) return false;
    uint32_t uses = type_uses[cardform_rows[line->field].type];
    uint32_t held = line->number != 0 ? USES_NUMBER : 0u;
    held |= line->text.len > 0 ? USES_TEXT : 0u;
    held |= line->quote != 0 ? USES_QUOTE : 0u;
    return (held & ~uses) == 0u && text_sound(line);
}

static bool card_sound(const cardform_card *card) {
    if (card->kind >= CARDFORM_KINDS || card->count > CARDFORM_LINES) return false;
    for (uint32_t place = 0; place < card->count; place++) {
        if (!line_sound(&card->lines[place])) return false;
    }
    return true;
}

static bool answer_sound(const cardform *answer) {
    if (answer->count > CARDFORM_CARDS) return false;
    for (uint32_t place = 0; place < answer->count; place++) {
        if (!card_sound(&answer->cards[place])) return false;
    }
    return true;
}

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_line(core_buf_t *into, const cardform_line *line) {
    const cardform_row *row = &cardform_rows[line->field];
    put_word(into, row->word);
    if ((type_uses[row->type] & USES_NUMBER) != 0u) {
        core_buf_put_char(into, ' ');
        core_buf_put_u64(into, line->number);
    }
    if (line->quote != 0) {
        put_word(into, " quote ");
        core_buf_put_u64(into, line->quote);
    } else if (line->text.len > 0) {
        core_buf_put_char(into, ' ');
        core_buf_put_str(into, line->text);
    }
    core_buf_put_char(into, '\n');
}

static void put_answer(core_buf_t *into, const cardform *answer) {
    put_word(into, "answer 1\n");
    core_buf_put_str(into, answer->words);
    core_buf_put_char(into, '\n');
    for (uint32_t place = 0; place < answer->count; place++) {
        const cardform_card *card = &answer->cards[place];
        put_word(into, "card ");
        put_word(into, cardform_shapes[card->kind].word);
        core_buf_put_char(into, '\n');
        for (uint32_t line = 0; line < card->count; line++) put_line(into, &card->lines[line]);
    }
}

static bool reads_back(const cardform *answer, core_str_t written) {
    cardform_refusal why;
    cardform_scan scan = {.why = &why};
    return cardform_scan_text(written, &scan) && scan.words.len == answer->words.len;
}

bool cardform_write(const cardform *answer, core_buf_t *into) {
    if (answer == NULL || into == NULL || core_buf_overflow(into) || !answer_sound(answer)) return false;
    core_buf_t before = *into;
    size_t start = core_buf_len(&before);
    put_answer(into, answer);
    if (!core_buf_overflow(into)) {
        core_str_t whole = core_buf_str(into);
        if (reads_back(answer, (core_str_t){whole.ptr + start, whole.len - start})) return true;
    }
    core_buf_truncate(into, start);
    *into = before;
    return false;
}
