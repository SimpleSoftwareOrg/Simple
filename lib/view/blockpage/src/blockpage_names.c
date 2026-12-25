#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

enum { NAMES_DIGITS = 5, NAMES_CONTROL = 0x20, NAMES_DELETE = 0x7F };

static const char *const names_children[] = {"child", "trigger", "content"};
static const char names_signs[] = "/_.-?=&%:+,";

static bool names_digit(char sign) {
    unsigned char letter = (unsigned char)sign;
    return letter >= '0' && letter <= '9';
}

static bool names_copy(core_str_t end) {
    return end.len == 2 && end.ptr[0] == 'x' && names_digit(end.ptr[1]) && end.ptr[1] != '0' && end.ptr[1] != '1';
}

bool blockpage_key_sound(core_str_t key) {
    size_t place = 1;
    if (key.len < 2 || key.len > BLOCKPAGE_KEY || key.ptr[0] != 'b' || key.ptr[1] == '0') return false;
    while (place < key.len && names_digit(key.ptr[place])) place++;
    if (place == 1 || place > NAMES_DIGITS + 1) return false;
    return place == key.len || names_copy((core_str_t){.ptr = key.ptr + place, .len = key.len - place});
}

static bool names_address_sign(char given) {
    unsigned char letter = (unsigned char)given;
    for (const char *sign = names_signs; *sign != '\0'; sign++) {
        if (given == *sign) return true;
    }
    return names_digit(given) || (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

bool blockpage_address_sound(core_str_t address) {
    if (address.len == 0 || address.len > BLOCKPAGE_ADDRESS_BYTES || address.ptr[0] != '/') return false;
    if (address.len > 1 && address.ptr[1] == '/') return false;
    for (size_t place = 0; place < address.len; place++) {
        if (!names_address_sign(address.ptr[place])) return false;
    }
    return true;
}

bool blockpage_words_sound(core_str_t words, size_t most) {
    const unsigned char *bytes = (const unsigned char *)words.ptr;
    size_t place = 0;
    if (words.len == 0 || words.len > most) return false;
    while (place < words.len) {
        size_t taken = json_utf8_seq_len(bytes + place, words.len - place);
        if (taken == 0 || bytes[place] < NAMES_CONTROL || bytes[place] == NAMES_DELETE) return false;
        place += taken;
    }
    return true;
}

bool blockpage_words_or_none(core_str_t words, size_t most) {
    return words.len == 0 || blockpage_words_sound(words, most);
}

void blockpage_go(core_buf_t *out, core_str_t address) {
    frame_put(out, ",'action':{'event':{'name':'_go.", (core_str_t){0});
    core_buf_put_str(out, address);
    frame_put(out, "','context':{}}}}", (core_str_t){0});
}

void blockpage_next(core_buf_t *out) {
    core_str_t written = core_buf_str(out);
    if (written.len > 0 && written.ptr[written.len - 1] != '[') core_buf_put_char(out, ',');
}

static void names_id(blockpage_work *work, core_str_t name) {
    frame_put(&work->parts, "'~__", work->key);
    core_buf_put_str(&work->parts, name);
    core_buf_put_char(&work->parts, '"');
}

static void names_path(blockpage_work *work, core_str_t path) {
    core_buf_truncate(&work->text, 0);
    if (path.len > 0 && path.ptr[0] == '/') {
        core_buf_put_char(&work->text, '/');
        core_buf_put_str(&work->text, work->key);
    }
    core_buf_put_str(&work->text, path);
    frame_put_string(&work->parts, core_buf_str(&work->text));
}

static void names_template(blockpage_work *work, core_str_t words) {
    core_str_t mark = core_str_from_cstr("${/");
    core_buf_truncate(&work->text, 0);
    for (size_t place = 0; place < words.len; place++) {
        core_str_t rest = {.ptr = words.ptr + place, .len = words.len - place};
        if (core_str_starts_with(rest, mark)) {
            core_buf_put_str(&work->text, mark);
            core_buf_put_str(&work->text, work->key);
            place += mark.len - 1;
        }
        core_buf_put_char(&work->text, words.ptr[place]);
    }
    frame_put_string(&work->parts, core_buf_str(&work->text));
}

static void names_open(blockpage_work *work, const json_value_t *value, bool args) {
    if (work->depth == BLOCKPAGE_DEPTH) {
        work->broken = true;
        return;
    }
    core_buf_put_char(&work->parts, json_type(value) == JSON_OBJECT ? '{' : '[');
    work->stops[work->depth] = (blockpage_stop){.value = value, .args = args};
    work->depth++;
}

static void names_enter(blockpage_work *work, core_str_t key, const json_value_t *value, bool args) {
    core_str_t text = {0};
    if (json_type(value) == JSON_OBJECT || json_type(value) == JSON_ARRAY) {
        names_open(work, value, core_str_eq(key, core_str_from_cstr("args")));
    } else if (json_get_str(value, &text) && core_str_eq(key, core_str_from_cstr("@path"))) {
        names_path(work, text);
    } else if (args && json_get_str(value, &text)) {
        names_template(work, text);
    } else {
        json_write(&work->parts, value);
    }
}

static void names_step(blockpage_work *work) {
    blockpage_stop *stop = &work->stops[work->depth - 1];
    bool object = json_type(stop->value) == JSON_OBJECT;
    size_t place = stop->next;
    if (place == json_len(stop->value)) {
        core_buf_put_char(&work->parts, object ? '}' : ']');
        work->depth--;
        return;
    }
    stop->next++;
    if (place > 0) core_buf_put_char(&work->parts, ',');
    core_str_t key = object ? json_key_at(stop->value, place) : (core_str_t){0};
    if (object) {
        frame_put_string(&work->parts, key);
        core_buf_put_char(&work->parts, ':');
    }
    names_enter(work, key, json_at(stop->value, place), stop->args);
}

static void names_value(blockpage_work *work, const json_value_t *value) {
    work->depth = 0;
    names_enter(work, (core_str_t){0}, value, false);
    while (work->depth > 0 && !work->broken) names_step(work);
}

static void names_list(blockpage_work *work, const json_value_t *children) {
    if (json_type(children) == JSON_OBJECT) {
        frame_put(&work->parts, "{'path':", (core_str_t){0});
        names_path(work, frame_key(children, "path"));
        frame_put(&work->parts, ",'componentId':", (core_str_t){0});
        names_id(work, frame_key(children, "componentId"));
        core_buf_put_char(&work->parts, '}');
        return;
    }
    core_buf_put_char(&work->parts, '[');
    for (size_t index = 0; index < json_len(children); index++) {
        core_str_t name = {0};
        if (!json_get_str(json_at(children, index), &name)) work->broken = true;
        if (index > 0) core_buf_put_char(&work->parts, ',');
        names_id(work, name);
    }
    core_buf_put_char(&work->parts, ']');
}

static bool names_child(core_str_t key) {
    for (size_t index = 0; index < sizeof names_children / sizeof *names_children; index++) {
        if (core_str_eq(key, core_str_from_cstr(names_children[index]))) return true;
    }
    return false;
}

static bool names_second_filled(blockpage_work *work, core_str_t key, const json_value_t *value) {
    core_str_t choice = {0};
    if (!core_str_eq(key, core_str_from_cstr("variant")) || !json_get_str(value, &choice)) return false;
    if (!core_str_eq(choice, core_str_from_cstr("primary"))) return false;
    bool second = work->filled;
    work->filled = true;
    work->piece.filled = true;
    return second;
}

static void names_member(blockpage_work *work, core_str_t key, const json_value_t *value) {
    core_str_t name = {0};
    if (names_second_filled(work, key, value)) return;
    core_buf_put_char(&work->parts, ',');
    frame_put_string(&work->parts, key);
    core_buf_put_char(&work->parts, ':');
    if (core_str_eq(key, core_str_from_cstr("children"))) {
        names_list(work, value);
    } else if (names_child(key) && json_get_str(value, &name)) {
        names_id(work, name);
    } else {
        names_value(work, value);
    }
}

static void names_rest(blockpage_work *work, const json_value_t *part, const char *skipped) {
    for (size_t index = 0; index < json_len(part); index++) {
        core_str_t key = json_key_at(part, index);
        if (core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr(skipped))) continue;
        names_member(work, key, json_at(part, index));
    }
    core_buf_put_char(&work->parts, '}');
}

static void names_around(blockpage_work *work, const screendoc_part *part, uint32_t source, const char *end) {
    core_buf_t *out = &work->parts;
    frame_put(out, ",{'id':'~__", work->key);
    frame_put(out, "~__", part->name);
    frame_put(out, end, (core_str_t){0});
    frame_put(out, "','component':'Column','children':{'path':'/~/", work->key);
    core_buf_put_str(out, work->block->doc->sources[source].name);
    frame_put(out, "/~','componentId':'_~'}}", core_str_from_cstr(end));
}

static void names_weight(blockpage_work *work, const json_value_t *part) {
    int64_t weight = 0;
    if (!json_get_i64(json_obj_get(part, core_str_from_cstr("weight")), &weight) || weight <= 0) return;
    frame_put(&work->parts, ",'weight':", work->key);
    core_buf_put_u64(&work->parts, (uint64_t)weight);
}

static void names_wrapped(blockpage_work *work, const screendoc_part *part, uint32_t source) {
    const screenframe_source *rows = &work->block->sources[source];
    core_buf_t *out = &work->parts;
    bool head = rows->before > 0 || rows->gone;
    frame_put(out, ",'component':'Column'", work->key);
    names_weight(work, part->value);
    frame_put(out, head ? ",'children':['~__" : ",'children':[", work->key);
    if (head) frame_put(out, "~__place',", part->name);
    frame_put(out, "'~__", work->key);
    frame_put(out, "~__rows','", part->name);
    frame_put(out, "~__", work->key);
    frame_put(out, "~__more']}", part->name);
    if (head) names_around(work, part, source, "place");
    names_around(work, part, source, "more");
    frame_put(out, ",{'id':'~__", work->key);
    frame_put(out, "~__rows'", part->name);
    names_rest(work, part->value, "weight");
}

void blockpage_document(blockpage_work *work) {
    const screendoc *doc = work->block->doc;
    for (uint32_t index = 0; index < doc->part_count && !work->broken; index++) {
        const screendoc_part *part = &doc->parts[index];
        uint32_t source = frame_list_of(doc, part->value);
        frame_put(&work->parts, ",{'id':", (core_str_t){0});
        names_id(work, part->name);
        if (source < doc->source_count) {
            names_wrapped(work, part, source);
        } else {
            names_rest(work, part->value, "id");
        }
    }
}
