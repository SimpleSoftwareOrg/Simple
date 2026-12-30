#include <string.h>

#include "lib/view/screenfile/src/screenfile_internal.h"
#include "lib/view/screenline/screenline.h"

enum { TELL_DEPTH = 24, TELL_KEY_BYTES = 48, TELL_BLANK = 32, TELL_DELETE = 127 };

void screenfile_at(screenfile_work *work, const char *list, size_t index) {
    core_buf_t path;
    if (!core_buf_init(&path, work->path, sizeof work->path)) return;
    core_buf_put_str(&path, core_str_from_cstr(list));
    if (list[0] != '\0') {
        core_buf_put_char(&path, '[');
        core_buf_put_u64(&path, index);
        core_buf_put_str(&path, core_str_from_cstr("]."));
    }
}

void screenfile_say(screenfile_work *work, const char *key, const char *words) {
    core_buf_t *why = work->desk->why;
    work->good = false;
    if (why == NULL) return;
    if (core_buf_len(why) > 0) core_buf_put_char(why, ' ');
    core_buf_put_str(why, core_str_from_cstr(work->path));
    core_buf_put_str(why, core_str_from_cstr(key));
    core_buf_put_str(why, core_str_from_cstr(": "));
    core_buf_put_str(why, core_str_from_cstr(words));
}

const json_value_t *screenfile_get(const json_value_t *object, const char *key) {
    return json_obj_get(object, core_str_from_cstr(key));
}

core_str_t screenfile_text(const json_value_t *value) {
    core_str_t text = {0};
    return json_get_str(value, &text) ? text : (core_str_t){0};
}

void *screenfile_room(screenfile_work *work, size_t bytes, size_t align) {
    void *place = core_arena_alloc(work->desk->room, bytes, align);
    if (place == NULL) {
        screenfile_say(work, "document", "the page has no room left for it.");
        return NULL;
    }
    memset(place, 0, bytes);
    return place;
}

const char *screenfile_kept(screenfile_work *work, core_str_t text) {
    if (text.len > 0 && memchr(text.ptr, '\0', text.len) != NULL) {
        screenfile_say(work, "text", "holds a zero byte.");
        return "";
    }
    char *place = screenfile_room(work, text.len + 1, 1);
    if (place == NULL) return "";
    if (text.len > 0) memcpy(place, text.ptr, text.len);
    return place;
}

const char *screenfile_word(screenfile_work *work, const json_value_t *object, screenfile_field field) {
    const json_value_t *value = screenfile_get(object, field.key);
    core_str_t text = screenfile_text(value);
    if (value == NULL && !field.needed) return "";
    if (json_type(value) != JSON_STRING || (field.needed && text.len == 0)) {
        screenfile_say(work, field.key, "is needed here as text.");
        return "";
    }
    if (text.len <= field.most) return screenfile_kept(work, text);
    screenfile_say(work, field.key, "is too long.");
    return "";
}

bool screenfile_flag(screenfile_work *work, const json_value_t *object, const char *key) {
    const json_value_t *value = screenfile_get(object, key);
    bool flag = false;
    if (value != NULL && !json_get_bool(value, &flag)) screenfile_say(work, key, "is true or false.");
    return flag;
}

uint32_t screenfile_count(screenfile_work *work, const json_value_t *object, const char *key, uint32_t most) {
    const json_value_t *value = screenfile_get(object, key);
    uint64_t number = 0;
    if (value == NULL) return 0;
    if (json_get_u64(value, &number) && number <= most) return number & UINT32_MAX;
    screenfile_say(work, key, "is a whole number inside its limits.");
    return 0;
}

const json_value_t *screenfile_list(screenfile_work *work, const json_value_t *object, const char *key, size_t most) {
    const json_value_t *list = screenfile_get(object, key);
    if (list == NULL) return NULL;
    if (json_type(list) == JSON_ARRAY && json_len(list) <= most) return list;
    screenfile_say(work, key, "is a list, and holds no more than fits here.");
    return NULL;
}

static bool tell_known(core_str_t key, const char *known) {
    core_str_t rest = core_str_from_cstr(known);
    core_str_t word = {0};
    core_str_t tail = {0};
    while (core_str_split_once(rest, core_str_from_cstr(" "), &word, &tail)) {
        if (core_str_eq(word, key)) return true;
        rest = tail;
    }
    return core_str_eq(rest, key);
}

static bool tell_plain(char sign) {
    unsigned char code = (unsigned char)sign;
    return code > TELL_BLANK && code < TELL_DELETE;
}

static void tell_unknown(screenfile_work *work, core_str_t given) {
    char key[TELL_KEY_BYTES] = {0};
    size_t bytes = given.len < sizeof key ? given.len : sizeof key - 1;
    memcpy(key, given.ptr, bytes);
    for (size_t index = 0; index < bytes; index++) {
        if (!tell_plain(key[index])) key[index] = '?';
    }
    screenfile_say(work, key, "is not known here.");
}

void screenfile_keys(screenfile_work *work, const json_value_t *object, const char *known) {
    if (json_type(object) != JSON_OBJECT) screenfile_say(work, "document", "is an object here.");
    for (size_t index = 0; json_type(object) == JSON_OBJECT && index < json_len(object); index++) {
        core_str_t given = json_key_at(object, index);
        if (!tell_known(given, known)) tell_unknown(work, given);
    }
}

static bool tell_term(const may_areas *areas, core_str_t text, screenblock_term *term) {
    core_str_t name = {0};
    core_str_t level = {0};
    if (areas == NULL || !core_str_split_once(text, core_str_from_cstr(" "), &name, &level)) return false;
    const may_area *area = may_area_named(areas, name);
    bool see = core_str_eq(level, core_str_from_cstr("1"));
    if (area == NULL || (!see && !core_str_eq(level, core_str_from_cstr("2")))) return false;
    *term = (screenblock_term){.area = area->number, .level = see ? SCREENBLOCK_SEE : SCREENBLOCK_CHANGE};
    return true;
}

static uint8_t tell_kind(core_str_t word) {
    static const char *const kinds[] = {[SCREENBLOCK_BASIC] = "basic", [SCREENBLOCK_OWN] = "own", [SCREENBLOCK_OWNER] = "owner"};
    for (uint8_t kind = SCREENBLOCK_BASIC; kind <= SCREENBLOCK_OWNER; kind++) {
        if (core_str_eq(word, core_str_from_cstr(kinds[kind]))) return kind;
    }
    return SCREENBLOCK_AREA;
}

static bool tell_areas(const screenfile_work *work, const json_value_t *terms, screenblock_need *need) {
    size_t count = json_len(terms);
    need->kind = SCREENBLOCK_AREA;
    for (size_t index = 0; index < count && index < SCREENBLOCK_TERMS; index++) {
        if (tell_term(work->desk->program->areas, screenfile_text(json_at(terms, index)), &need->terms[index])) need->term_count++;
    }
    return need->term_count == count && screenblock_need_sound(need);
}

void screenfile_need(screenfile_work *work, const json_value_t *object, screenblock_need *need) {
    const json_value_t *terms = screenfile_get(object, "need");
    const bool listed = json_type(terms) == JSON_ARRAY;
    *need = (screenblock_need){.kind = tell_kind(screenfile_text(json_at(terms, 0))), .rule = SCREENBLOCK_ALL};
    if (listed && json_len(terms) == 1 && need->kind != SCREENBLOCK_AREA) return;
    if (screenfile_flag(work, object, "any")) need->rule = SCREENBLOCK_ANY;
    if (tell_areas(work, terms, need) && listed) return;
    screenfile_say(work, "need", "is [\"basic\"], [\"own\"], [\"owner\"], or one to three areas with a level, such as [\"stock 1\"].");
}

static void tell_name(screenfile_work *work, const json_value_t *root, core_str_t name) {
    if (!core_str_eq(screenfile_text(screenfile_get(root, "name")), name)) screenfile_say(work, "name", "must be the name it is stored under.");
    if (screenline_is_name(name) && name.len <= SCREENFILE_NAME_BYTES) return;
    screenfile_say(work, "name", "has at most 24 small letters, digits and _, a letter first.");
}

const json_value_t *screenfile_open(screenfile_work *work, core_str_t name, core_str_t text) {
    const json_limits_t limits = {.max_depth = TELL_DEPTH, .max_input = SCREENFILE_TEXT_BYTES, .max_string = SCREENFILE_TEXT_BYTES,
                                  .max_elements = SCREENDOC_VALUES_MAX};
    const json_value_t *root = NULL;
    size_t place = 0;
    json_err_t error = json_parse(work->desk->scratch, text, &limits, (json_output_t){&root, &place});
    if (error == JSON_E_LIMIT || error == JSON_E_DEPTH || error == JSON_E_NOMEM) {
        screenfile_say(work, "document", "is longer than 32768 bytes, holds more than 3000 values, or lists inside lists too deep.");
        return NULL;
    }
    if (error != JSON_OK || json_type(root) != JSON_OBJECT) {
        screenfile_say(work, "document", "is no JSON object.");
        return NULL;
    }
    tell_name(work, root, name);
    return root;
}
