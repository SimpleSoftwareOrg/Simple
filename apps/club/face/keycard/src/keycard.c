#include "apps/club/face/keycard/src/keycard_internal.h"

static const char *const keycard_ids[KEYCARD_KEYS] = {"key_1", "key_2", "key_3"};

static void keycard_row(rows *builder, uint32_t shape, const char *id) {
    rows_begin(builder, shape & UINT16_MAX);
    rows_text_data(builder, KEYCARD_KEY_ID, core_str_from_cstr(id));
}

static bool keycard_any_used(const keycard_ask *ask) {
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        if (ask->used[key]) return true;
    }
    return false;
}

static bool keycard_used_wanting(const keycard_ask *ask) {
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        bool wanting = ask->held[key] >= KEYCARD_HELD_MISSING;
        if (wanting && ask->used[key]) return true;
    }
    return false;
}

static bool keycard_shown(const keycard_ask *ask, keycard_count count) {
    if (ask->state < KEYCARD_OPEN || ask->state > KEYCARD_REFUSES) return false;
    bool fine = ask->state == KEYCARD_OPEN && count.wanting == 0 && count.refused == 0;
    if (ask->show != KEYCARD_SHOW_NOW) return fine == (ask->show == KEYCARD_SHOW_FINE);
    return ask->state == KEYCARD_OPEN ? keycard_used_wanting(ask) : keycard_any_used(ask);
}

bool keycard_shows(const keycard_ask *ask, keycard_show show) {
    keycard_ask asked = *ask;
    asked.show = show;
    return keycard_shown(&asked, keycard_count_of(&asked));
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
}

static void keycard_bare(rows *builder, const keycard_ask *ask, uint32_t key) {
    char room[KEYCARD_TEXT_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, room, sizeof room)) return;
    core_buf_put_str(&line, core_str_from_cstr(keycard_names[key].row));
    const char *word = ": key there";
    if (ask->held[key] == KEYCARD_HELD_MISSING) word = ": key missing";
    if (ask->held[key] == KEYCARD_HELD_UNUSABLE) word = ": enter the key again";
    if (ask->held[key] == KEYCARD_HELD_REFUSED) word = ": the set-up needs a look";
    core_buf_put_str(&line, core_str_from_cstr(word));
    keycard_row(builder, KEYCARD_SHAPE_BARE, keycard_ids[key]);
    rows_text_data(builder, KEYCARD_KEY_LINE, core_buf_str(&line));
}

static void keycard_key(rows *builder, const keycard_ask *ask, uint32_t key) {
    keycard_held held = ask->held[key];
    if (held == KEYCARD_HELD_NOT_KNOWN) return;
    if (!ask->linked || held == KEYCARD_HELD_REFUSED) {
        keycard_bare(builder, ask, key);
        return;
    }
    keycard_row(builder, KEYCARD_SHAPE_KEY + key, keycard_ids[key]);
    rows_text_data(builder, KEYCARD_KEY_NAME, core_str_from_cstr(keycard_names[key].row));
    if (held != KEYCARD_HELD_THERE) rows_text_data(builder, KEYCARD_KEY_WANTS, core_str_from_cstr(held == KEYCARD_HELD_MISSING ? "Missing" : "Not usable"));
    rows_text_data(builder, KEYCARD_KEY_WAY, core_str_from_cstr(held == KEYCARD_HELD_MISSING ? "Add" : "Replace"));
}

static void keycard_button(rows *builder, const keycard_ask *ask, keycard_count count) {
    if (!ask->linked) return;
    if (ask->state == KEYCARD_LOCKED) {
        keycard_row(builder, KEYCARD_SHAPE_UNLOCK, "unlock");
        rows_text_data(builder, KEYCARD_KEY_LABEL, core_str_from_cstr("Unlock"));
    }
    if (count.wanting != 1) return;
    keycard_row(builder, KEYCARD_SHAPE_ADD + count.first, keycard_ids[count.first]);
    rows_text_data(builder, KEYCARD_KEY_LABEL, core_str_from_cstr(count.unusable == 0 ? "Add the key" : "Enter the key again"));
}

void keycard_fill(rows *builder, const keycard_ask *ask) {
    if (builder == NULL || ask == NULL) return;
    keycard_count count = keycard_count_of(ask);
    if (!keycard_shown(ask, count)) return;
    keycard_row(builder, KEYCARD_SHAPE_CARD, "keys");
    keycard_head(builder, ask, count);
    keycard_button(builder, ask, count);
    if (ask->state != KEYCARD_OPEN) return;
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) keycard_key(builder, ask, keycard_order[place]);
}
