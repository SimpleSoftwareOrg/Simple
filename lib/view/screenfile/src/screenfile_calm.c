#include <stddef.h>
#include <string.h>

#include "lib/view/screenfile/src/screenfile_internal.h"

enum { CALM_TEN = 10 };

typedef struct calm_piece {
    core_str_t plain;
    core_str_t name;
    bool open;
    uint8_t reserved[7];
} calm_piece;

static bool calm_next(core_str_t *rest, calm_piece *piece) {
    core_str_t behind = {0};
    if (rest->len == 0) return false;
    *piece = (calm_piece){.plain = *rest};
    if (!core_str_split_once(*rest, core_str_from_cstr("${"), &piece->plain, &behind)) {
        *rest = (core_str_t){0};
        return true;
    }
    piece->open = !core_str_split_once(behind, core_str_from_cstr("}"), &piece->name, rest);
    return true;
}

static const screenblock_setting *calm_setting_of(const screenblock_row *row, core_str_t key) {
    for (uint32_t index = 0; index < row->setting_count; index++) {
        if (row->settings[index].key != NULL && core_str_eq(core_str_from_cstr(row->settings[index].key), key)) return &row->settings[index];
    }
    return NULL;
}

static size_t calm_longest(const screenblock_setting *setting) {
    size_t longest = 1;
    if (setting->kind == SCREENBLOCK_FROM_READ) return SCREENDOC_ARGUMENT_BYTES;
    for (uint32_t left = setting->most / CALM_TEN; left > 0; left /= CALM_TEN) longest++;
    for (uint32_t index = 0; index < setting->choice_count; index++) {
        size_t bytes = strlen(setting->choices[index]);
        longest = bytes > longest ? bytes : longest;
    }
    return longest;
}

static void calm_check_text(screenfile_work *work, const char *key, const char *text, const screenblock_row *row) {
    core_str_t rest = core_str_from_cstr(text);
    size_t bytes = 0;
    calm_piece piece;
    while (calm_next(&rest, &piece)) {
        const screenblock_setting *setting = calm_setting_of(row, piece.name);
        bytes += piece.plain.len;
        if (piece.open || (piece.name.ptr != NULL && setting == NULL)) {
            screenfile_say(work, key, "between ${ and } stands the key of a setting of this block.");
            return;
        }
        if (setting != NULL) bytes += calm_longest(setting);
    }
    if (bytes > SCREENFILE_WORDS_BYTES) screenfile_say(work, key, "is too long with the longest value of its settings.");
}

static uint8_t calm_when_of(const char *word) {
    static const char *const words[] = {[SCREENFILE_VIEWER] = "viewer", [SCREENFILE_CLOSED] = "closed", [SCREENFILE_TONIGHT] = "tonight"};
    for (uint8_t when = SCREENFILE_VIEWER; when <= SCREENFILE_TONIGHT; when++) {
        if (core_str_eq(core_str_from_cstr(word), core_str_from_cstr(words[when]))) return when;
    }
    return SCREENFILE_ELSE;
}

static void calm_by_setting(screenfile_work *work, const json_value_t *given, const screenblock_row *row, screenfile_calm *calm) {
    core_buf_t sentence = {0};
    screenfile_keys(work, given, "setting is text");
    calm->when = SCREENFILE_SETTING;
    calm->setting = screenfile_word(work, given, (screenfile_field){.key = "setting", .most = SCREENFILE_NAME_BYTES, .needed = true});
    calm->value = screenfile_word(work, given, (screenfile_field){.key = "is", .most = SCREENDOC_ARGUMENT_BYTES, .needed = true});
    const screenblock_setting *setting = calm_setting_of(row, core_str_from_cstr(calm->setting));
    if (setting == NULL) {
        screenfile_say(work, "setting", "is no setting of this block.");
    } else if (!screenblock_setting_takes(setting, core_str_from_cstr(calm->value), &sentence)) {
        screenfile_say(work, "is", "is no value of this setting.");
    }
}

static void calm_one(screenfile_work *work, const json_value_t *given, const screenblock_row *row, screenfile_calm *calm) {
    calm->text = screenfile_word(work, given, (screenfile_field){.key = "text", .most = SCREENFILE_WORDS_BYTES, .needed = true});
    calm_check_text(work, "text", calm->text, row);
    if (screenfile_get(given, "setting") != NULL) {
        calm_by_setting(work, given, row, calm);
        return;
    }
    screenfile_keys(work, given, "when text");
    if (screenfile_get(given, "when") == NULL) return;
    calm->when = calm_when_of(screenfile_word(work, given, (screenfile_field){.key = "when", .most = SCREENFILE_NAME_BYTES, .needed = true}));
    if (calm->when == SCREENFILE_ELSE) screenfile_say(work, "when", "is viewer, closed or tonight.");
}

static void calm_go_to(screenfile_work *work, const char *before, size_t index) {
    core_buf_t path;
    if (!core_buf_init(&path, work->path, sizeof work->path)) return;
    core_buf_put_str(&path, core_str_from_cstr(before));
    core_buf_put_str(&path, core_str_from_cstr("words.calm["));
    core_buf_put_u64(&path, index);
    core_buf_put_str(&path, core_str_from_cstr("]."));
}

static void calm_list(screenfile_work *work, const json_value_t *list, const screenblock_row *row, screenfile_calm *cases) {
    char before[SCREENFILE_PATH_BYTES];
    size_t count = json_len(list);
    memcpy(before, work->path, sizeof before);
    for (size_t index = 0; index < count; index++) {
        calm_go_to(work, before, index);
        calm_one(work, json_at(list, index), row, &cases[index]);
        bool last = index + 1 == count;
        if (last != (cases[index].when == SCREENFILE_ELSE)) screenfile_say(work, "when", "stands in every case but the last one.");
    }
    memcpy(work->path, before, sizeof before);
}

void screenfile_calms_read(screenfile_work *work, const json_value_t *given, const screenblock_row *row, screenfile_calms *calms) {
    const json_value_t *calm = screenfile_get(given, "calm");
    bool many = json_type(calm) == JSON_ARRAY;
    size_t count = many ? json_len(calm) : 1;
    if (calm == NULL) return;
    if (count == 0 || count > SCREENFILE_CALMS) {
        screenfile_say(work, "words.calm", "is a text or a list of 1 to 6 cases.");
        return;
    }
    screenfile_calm *cases = screenfile_room(work, count * sizeof *cases, _Alignof(screenfile_calm));
    if (cases == NULL) return;
    *calms = (screenfile_calms){.cases = cases, .count = count & UINT8_MAX};
    if (many) {
        calm_list(work, calm, row, cases);
        return;
    }
    cases->text = screenfile_word(work, given, (screenfile_field){.key = "calm", .most = SCREENFILE_WORDS_BYTES, .needed = true});
    calm_check_text(work, "words.calm", cases->text, row);
}

static core_str_t calm_value_of(const screenfile_now *now, core_str_t name) {
    for (uint32_t index = 0; index < now->value_count; index++) {
        if (core_str_eq(now->values[index].name, name)) return now->values[index].value;
    }
    return (core_str_t){0};
}

static bool calm_fits(const screenfile_calm *calm, const screenfile_now *now) {
    if (calm->when == SCREENFILE_VIEWER) return now->viewer;
    if (calm->when == SCREENFILE_CLOSED) return now->closed;
    if (calm->when == SCREENFILE_TONIGHT) return now->tonight;
    if (calm->when != SCREENFILE_SETTING) return true;
    return core_str_eq(calm_value_of(now, core_str_from_cstr(calm->setting)), core_str_from_cstr(calm->value));
}

static const char *calm_filled(const char *text, const screenfile_now *now, core_arena_t *room) {
    core_str_t rest = core_str_from_cstr(text);
    core_buf_t out;
    calm_piece piece;
    if (core_str_find(rest, core_str_from_cstr("${")) == CORE_NPOS) return text;
    char *place = core_arena_alloc(room, SCREENFILE_WORDS_BYTES + 1, 1);
    if (place == NULL || !core_buf_init(&out, place, SCREENFILE_WORDS_BYTES + 1)) return "";
    while (calm_next(&rest, &piece)) {
        core_buf_put_str(&out, piece.plain);
        core_buf_put_str(&out, calm_value_of(now, piece.name));
    }
    return core_buf_overflow(&out) ? "" : core_buf_cstr(&out);
}

static const char *calm_now(const screenfile_calms *calms, const screenfile_now *now, core_arena_t *room) {
    uint32_t index = 0;
    while (index + 1 < calms->count && !calm_fits(&calms->cases[index], now)) index++;
    return calm_filled(calms->cases[index].text, now, room);
}

const pageblocks_words *screenfile_words_now(const screenfile_block *block, const screenfile_now *now, core_arena_t *room) {
    pageblocks_words *words = core_arena_alloc(room, sizeof block->words, _Alignof(pageblocks_words));
    if (words == NULL) return block->words;
    memcpy(words, block->words, sizeof block->words);
    for (uint32_t place = 0; place < SCREENBLOCK_SOURCES; place++) {
        if (block->calms[place].count > 0) words[place].calm = calm_now(&block->calms[place], now, room);
    }
    return words;
}
