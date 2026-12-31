#include <string.h>

#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screendiff/src/screendiff_internal.h"

enum { WORDS_MOST = 72, WORDS_ROOM = 256, WORDS_FIRST_SMALL = 0x21, WORDS_LAST_SMALL = 0x7E };

static const char words_more[] = "\u2026";

static void words_clip(core_buf_t *out, core_str_t text) {
    blockpage_clean(out, text, WORDS_MOST + sizeof words_more - 1);
}

static bool words_small(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte < WORDS_FIRST_SMALL || byte > WORDS_LAST_SMALL) return false;
    }
    return name.len > 0 && name.len <= SCREENDIFF_NAME_BYTES;
}

static bool words_begin(const diff_work *work, const core_buf_t *out) {
    return core_buf_len(out) == core_str_from_cstr(work->prefix).len;
}

static void words_nameless(const diff_work *work, core_buf_t *out) {
    core_str_t noun = core_str_from_cstr(work->noun);
    core_buf_put_char(out, words_begin(work, out) ? 'A' : 'a');
    core_buf_put_str(out, (core_str_t){.ptr = noun.ptr + 1, .len = noun.len - 1});
    if (work->block.len == 0) return;
    core_buf_put_str(out, core_str_from_cstr(" in \""));
    words_clip(out, work->block);
    core_buf_put_char(out, '"');
}

static void words_spot(const diff_work *work, core_buf_t *out, const char *before) {
    if (work->about.len == 0) {
        words_nameless(work, out);
        return;
    }
    core_buf_put_str(out, core_str_from_cstr(before));
    core_buf_put_char(out, '"');
    words_clip(out, work->about);
    core_buf_put_char(out, '"');
}

static core_str_t words_name(const diff_work *work, const char *form) {
    core_str_t text = core_str_from_cstr(form);
    bool spot = core_str_find(text, core_str_from_cstr("~p")) != CORE_NPOS || core_str_find(text, core_str_from_cstr("~b")) != CORE_NPOS;
    return spot && work->about.len == 0 ? work->small : work->name;
}

static void words_part(const diff_work *work, core_buf_t *out, char sign, const diff_said *said) {
    if (sign == 'n') words_clip(out, said->now);
    if (sign == 'w') words_clip(out, said->was);
    if (sign == 'k') words_clip(out, said->key);
    if (sign == 'a') words_clip(out, work->about);
    if (sign == 'p') words_spot(work, out, "");
    if (sign == 'b') words_spot(work, out, words_begin(work, out) ? "The button " : "the button ");
}

static void words_form(const diff_work *work, core_buf_t *out, const char *form, const diff_said *said) {
    core_str_t rest = core_str_from_cstr(form);
    core_str_t head = {0};
    while (core_str_split_once(rest, core_str_from_cstr("~"), &head, &rest) && rest.len > 0) {
        core_buf_put_str(out, head);
        words_part(work, out, rest.ptr[0], said);
        rest = (core_str_t){.ptr = rest.ptr + 1, .len = rest.len - 1};
    }
    core_buf_put_str(out, head);
}

void diff_say(diff_work *work, const char *form, const diff_said *said) {
    screendiff *found = work->found;
    core_str_t name = words_name(work, form);
    core_buf_t out;
    found->count++;
    if (found->count > SCREENDIFF_LINES) return;
    screendiff_line *line = &found->lines[found->count - 1];
    CORE_BUF_START(&out, line->words);
    core_buf_put_str(&out, core_str_from_cstr(work->prefix));
    words_form(work, &out, form, said);
    line->bytes = core_at_most_u16(core_buf_len(&out), UINT16_MAX);
    line->name_bytes = 0;
    if (!words_small(name)) return;
    memcpy(line->name, name.ptr, name.len);
    line->name_bytes = core_at_most_u16(name.len, UINT16_MAX);
}

static bool words_alike(const screendiff_line *line, size_t begin, const screendiff_line *other) {
    if (line->bytes != begin + other->bytes || line->name_bytes != other->name_bytes) return false;
    return memcmp(line->words + begin, other->words, other->bytes) == 0 && memcmp(line->name, other->name, other->name_bytes) == 0;
}

void diff_say_once(diff_work *work, const char *form, const diff_said *said) {
    screendiff *found = work->found;
    size_t begin = core_str_from_cstr(work->prefix).len;
    diff_say(work, form, said);
    if (begin == 0 || found->count > SCREENDIFF_LINES) return;
    for (uint32_t index = 0; index + 1 < found->count; index++) {
        if (!words_alike(&found->lines[found->count - 1], begin, &found->lines[index])) continue;
        found->count--;
        return;
    }
}

void *diff_take(diff_work *work, size_t bytes, size_t align) {
    void *room = core_arena_alloc(work->arena, bytes, align);
    work->full = work->full || room == NULL;
    return room;
}

bool diff_room(diff_work *work, core_buf_t *out) {
    char *room = diff_take(work, WORDS_ROOM, 1);
    return room != NULL && core_buf_init(out, room, WORDS_ROOM);
}

static bool words_plain_list(const json_value_t *list) {
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_type(json_at(list, index)) != JSON_STRING) return false;
    }
    return json_type(list) == JSON_ARRAY;
}

static void words_list(core_buf_t *out, const json_value_t *list) {
    for (size_t index = 0; index < json_len(list); index++) {
        if (index > 0) core_buf_put_str(out, core_str_from_cstr(", "));
        core_buf_put_str(out, diff_string(json_at(list, index)));
    }
}

core_str_t diff_value(diff_work *work, const json_value_t *value) {
    core_str_t text = {0};
    core_buf_t out;
    bool flag = false;
    bool written = true;
    if (json_get_str(value, &text) || json_number_text(value, &text)) return text;
    if (json_get_bool(value, &flag)) return core_str_from_cstr(flag ? "yes" : "no");
    if (value == NULL || !diff_room(work, &out)) return (core_str_t){0};
    if (words_plain_list(value)) words_list(&out, value);
    else written = json_write(&out, value);
    return !written || core_buf_overflow(&out) ? core_str_from_cstr(words_more) : core_buf_str(&out);
}

core_str_t diff_spaced(diff_work *work, core_str_t name) {
    core_buf_t out;
    if (name.len >= WORDS_ROOM || !diff_room(work, &out)) return name;
    for (size_t index = 0; index < name.len; index++) {
        if (name.ptr[index] == '_') core_buf_put_char(&out, ' ');
        else core_buf_put_char(&out, name.ptr[index]);
    }
    return core_buf_str(&out);
}

core_str_t diff_title(diff_work *work, const screendiff_name *wanted) {
    core_str_t title = {0};
    if (work->ask->title != NULL) title = work->ask->title(work->ask->context, wanted);
    if (title.len > 0) return title;
    return diff_spaced(work, wanted->kind == SCREENDIFF_OF_SETTING ? wanted->key : wanted->name);
}

static void words_who_one(core_buf_t *out, core_str_t right) {
    const char *words = NULL;
    if (core_str_eq(right, core_str_from_cstr("basic"))) words = "everybody on the team";
    if (core_str_eq(right, core_str_from_cstr("own"))) words = "everybody on the team, each their own";
    if (core_str_eq(right, core_str_from_cstr("owner"))) words = "the owners only";
    if (words != NULL) {
        core_buf_put_str(out, core_str_from_cstr(words));
        return;
    }
    core_buf_put_str(out, core_str_from_cstr("people with the right \""));
    core_buf_put_str(out, right);
    core_buf_put_char(out, '"');
}

core_str_t diff_who(diff_work *work, const json_value_t *root) {
    const json_value_t *need = diff_get(root, "need");
    core_buf_t out;
    if (json_len(need) == 0 || !diff_room(work, &out)) return core_str_from_cstr("nobody");
    for (size_t index = 0; index < json_len(need); index++) {
        if (index > 0) core_buf_put_str(&out, core_str_from_cstr(diff_empty(diff_get(root, "any")) ? " and " : " or "));
        words_who_one(&out, diff_string(json_at(need, index)));
    }
    return core_buf_overflow(&out) ? core_str_from_cstr(words_more) : core_buf_str(&out);
}

static size_t words_shared(core_str_t one, core_str_t other, bool from_end, const char *quote) {
    size_t most = one.len < other.len ? one.len : other.len;
    size_t border = 0;
    for (size_t same = 0; same < most; same++) {
        size_t here = from_end ? one.len - 1 - same : same;
        size_t there = from_end ? other.len - 1 - same : same;
        if (one.ptr[here] != other.ptr[there]) break;
        if (one.ptr[here] == ' ' || one.ptr[here] == *quote) border = same + 1;
    }
    return border;
}

diff_said diff_middle(core_str_t now, core_str_t was, bool always) {
    diff_said said = {.now = now, .was = was};
    if (now.len == 0 || was.len == 0 || (!always && now.len <= WORDS_MOST && was.len <= WORDS_MOST)) return said;
    const char *quote = always ? "'" : " ";
    size_t start = words_shared(now, was, false, quote);
    said.now = (core_str_t){.ptr = now.ptr + start, .len = now.len - start};
    said.was = (core_str_t){.ptr = was.ptr + start, .len = was.len - start};
    size_t end = words_shared(said.now, said.was, true, quote);
    said.now.len -= end;
    said.was.len -= end;
    return said;
}
