#include "apps/club/face/keycard/src/keycard_internal.h"

static bool keycard_any_used(const keycard_ask *ask) {
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        if (ask->used[key]) return true;
    }
    return false;
}

static bool keycard_shown(const keycard_ask *ask, keycard_count count) {
    if (ask->state < KEYCARD_OPEN || ask->state > KEYCARD_REFUSES) return false;
    bool fine = ask->state == KEYCARD_OPEN && count.wanting == 0 && count.refused == 0;
    if (ask->show != KEYCARD_SHOW_NOW) return fine == (ask->show == KEYCARD_SHOW_FINE);
    return ask->state == KEYCARD_OPEN ? !fine : keycard_any_used(ask);
}

bool keycard_shows(const keycard_ask *ask, keycard_show show) {
    keycard_ask asked = *ask;
    asked.show = show;
    return keycard_shown(&asked, keycard_count_of(&asked));
}

bool keycard_adds(const keycard_ask *ask, uint32_t key) {
    return ask->linked && ask->state == KEYCARD_OPEN && key < KEYCARD_KEYS && keycard_wants(ask->held[key]);
}

uint32_t keycard_go(const keycard_ask *ask) {
    keycard_count count = keycard_count_of(ask);
    if (!ask->linked || !keycard_shown(ask, count)) return KEYCARD_GO_NOWHERE;
    if (ask->state == KEYCARD_LOCKED) return KEYCARD_GO_UNLOCK;
    if (ask->state != KEYCARD_OPEN) return KEYCARD_GO_NOWHERE;
    if (ask->show == KEYCARD_SHOW_FINE) return KEYCARD_GO_KEYS;
    return ask->show == KEYCARD_SHOW_NOW && count.wanting > 0 ? KEYCARD_GO_KEY + count.first : KEYCARD_GO_NOWHERE;
}

static const char *keycard_go_words(const keycard_ask *ask, keycard_count count, uint32_t way) {
    if (way == KEYCARD_GO_UNLOCK) return "Unlock";
    if (way == KEYCARD_GO_KEYS) return "Open the key store";
    if (ask->held[count.first] == KEYCARD_HELD_UNUSABLE) return "Enter the key again";
    return count.wanting == 1 ? "Add the key" : "Add the first key";
}

static void keycard_head(rows *builder, const keycard_ask *ask, keycard_count count) {
    char room[KEYCARD_TEXT_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, room, sizeof room)) return;
    keycard_title(ask, count, &words);
    rows_text_data(builder, KEYCARD_KEY_TITLE, core_buf_str(&words));
    core_buf_truncate(&words, 0);
    keycard_sentence(ask, count, &words);
    rows_text_data(builder, KEYCARD_KEY_TEXT, core_buf_str(&words));
    uint32_t way = keycard_go(ask);
    if (way != KEYCARD_GO_NOWHERE) rows_text_data(builder, KEYCARD_KEY_GO, core_str_from_cstr(keycard_go_words(ask, count, way)));
}

static void keycard_named(core_buf_t *line, uint32_t key, const char *word) {
    core_buf_put_str(line, core_str_from_cstr(keycard_names[key].row));
    core_buf_put_str(line, core_str_from_cstr(word));
}

static void keycard_buttons(rows *builder, const keycard_ask *ask) {
    char room[KEYCARD_TEXT_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, room, sizeof room)) return;
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        if (!keycard_adds(ask, key)) continue;
        const char *word = ask->held[key] == KEYCARD_HELD_MISSING ? ": add the key" : ": enter the key again";
        core_buf_truncate(&line, 0);
        keycard_named(&line, key, word);
        rows_text_data(builder, (KEYCARD_KEY_ADD + key) & UINT8_MAX, core_buf_str(&line));
    }
}

static const char *keycard_line_word(const keycard_ask *ask, uint32_t key) {
    if (ask->held[key] == KEYCARD_HELD_REFUSED) return ": the set-up needs a look. ";
    if (ask->linked) return NULL;
    if (ask->held[key] == KEYCARD_HELD_MISSING) return ": key missing. ";
    return ask->held[key] == KEYCARD_HELD_UNUSABLE ? ": key not usable. " : NULL;
}

static void keycard_line(rows *builder, const keycard_ask *ask, keycard_count count) {
    char room[KEYCARD_TEXT_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, room, sizeof room)) return;
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) {
        const char *word = keycard_line_word(ask, keycard_order[place]);
        if (word != NULL) keycard_named(&line, keycard_order[place], word);
    }
    if (count.there > 0) core_buf_put_u64(&line, count.there);
    if (count.there > 0) core_buf_put_str(&line, core_str_from_cstr(count.there == 1 ? " key there." : " keys there."));
    if (core_buf_len(&line) == 0) core_buf_put_str(&line, core_str_from_cstr(ask->state == KEYCARD_OPEN ? "No key is there yet." : keycard_shut_words(ask)));
    rows_text_data(builder, KEYCARD_KEY_LINE, core_buf_str(&line));
}

void keycard_fill(rows *builder, const keycard_ask *ask) {
    if (builder == NULL || ask == NULL) return;
    keycard_count count = keycard_count_of(ask);
    if (!keycard_shown(ask, count)) return;
    rows_begin(builder, KEYCARD_SHAPE_CARD);
    rows_text_data(builder, KEYCARD_KEY_ID, core_str_from_cstr("keys"));
    keycard_head(builder, ask, count);
    if (ask->show != KEYCARD_SHOW_WRONG) return;
    keycard_buttons(builder, ask);
    keycard_line(builder, ask, count);
}
