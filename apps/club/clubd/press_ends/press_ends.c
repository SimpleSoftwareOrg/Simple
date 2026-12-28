#include "apps/club/clubd/press_ends/press_ends.h"

#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "apps/club/face/face_collect_knowhow.h"
#include "apps/club/face/face_collect_posts.h"
#include "lib/base/core/arena.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/front/system/front_press.h"

enum {
    ENDS_AUDIENCE_BYTES = 128,
    ENDS_PERSON_BYTES = 4,
    ENDS_INPUT_BYTES = 160,
    ENDS_NIBBLES = 16,
    ENDS_ARENA_BYTES = 8192,
    ENDS_ADDRESS_BYTES = 80,
    ENDS_UTF8_TAIL_MASK = 0xC0,
    ENDS_UTF8_TAIL = 0x80
};

typedef struct ends_thing {
    core_str_t address;
    core_str_t title;
} ends_thing;

static const char ENDS_LABEL[] = "clubd press mark\n";
static const char ENDS_DIGITS[] = "0123456789abcdef";

static const char *const ends_outcomes[] = {
    [PRESS_STATUS_UNKNOWN] = "unknown", [PRESS_STATUS_DONE] = "done", [PRESS_STATUS_REFUSED] = "refused",
    [PRESS_STATUS_NOT_KNOWN] = "unknown", [PRESS_STATUS_WAITS] = "waits", [PRESS_STATUS_OPEN] = "open"};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char ends_arena_bytes[ENDS_ARENA_BYTES];
static char ends_post_title[POSTING_SHEETS_TITLE_BYTES];
static char ends_address[ENDS_ADDRESS_BYTES];
static char ends_kept[PAGESERVE_TEXT_BYTES];
static json_writer_t ends_writer;

static bool ends_mark(core_str_t audience, uint32_t person, uint8_t mark[PRESS_ENDS_MARK_BYTES]) {
    unsigned char input[ENDS_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    size_t label = sizeof ENDS_LABEL - 1u;
    if (person == 0 || audience.len > ENDS_AUDIENCE_BYTES) return false;
    memcpy(input, ENDS_LABEL, label);
    if (audience.len > 0) memcpy(input + label, audience.ptr, audience.len);
    for (uint32_t place = 0; place < ENDS_PERSON_BYTES; place++) input[label + audience.len + place] = person >> (place * 8u) & UINT8_MAX;
    if (!sha256_of(input, label + audience.len + ENDS_PERSON_BYTES, digest)) return false;
    memcpy(mark, digest, PRESS_ENDS_MARK_BYTES);
    return true;
}

bool press_ends_is_mark_of(core_str_t audience, uint32_t person, const uint8_t mark[PRESS_ENDS_MARK_BYTES]) {
    uint8_t own[PRESS_ENDS_MARK_BYTES];
    return ends_mark(audience, person, own) && memcmp(own, mark, sizeof own) == 0;
}

static void ends_member(json_writer_t *writer, const char *name, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_string(writer, value);
}

static void ends_put_mark(json_writer_t *writer, core_str_t audience, uint32_t person) {
    uint8_t mark[PRESS_ENDS_MARK_BYTES];
    char signs[PRESS_ENDS_MARK_BYTES * 2];
    size_t len = 0;
    if (ends_mark(audience, person, mark)) {
        len = sizeof signs;
        for (size_t place = 0; place < sizeof mark; place++) {
            signs[place * 2u] = ENDS_DIGITS[mark[place] / ENDS_NIBBLES];
            signs[place * 2u + 1u] = ENDS_DIGITS[mark[place] % ENDS_NIBBLES];
        }
    }
    ends_member(writer, "me", (core_str_t){.ptr = signs, .len = len});
}

static uint8_t ends_nibble(char sign) {
    const char *found = memchr(ENDS_DIGITS, sign, ENDS_NIBBLES);
    return found == NULL ? 0 : (found - ENDS_DIGITS) & UINT8_MAX;
}

static void ends_number(core_str_t signs, uint8_t number[PRESS_NUMBER_BYTES]) {
    for (size_t place = 0; place < PRESS_NUMBER_BYTES; place++) {
        uint32_t value = (uint32_t)ends_nibble(signs.ptr[place * 2u]) * ENDS_NIBBLES + ends_nibble(signs.ptr[place * 2u + 1u]);
        number[place] = value & UINT8_MAX;
    }
}

static core_str_t ends_cut(core_str_t title) {
    size_t len = title.len;
    if (len <= PRESS_ENDS_TITLE_BYTES) return title;
    len = PRESS_ENDS_TITLE_BYTES;
    while (len > 0 && ((unsigned char)title.ptr[len] & ENDS_UTF8_TAIL_MASK) == ENDS_UTF8_TAIL) len--;
    return (core_str_t){.ptr = title.ptr, .len = len};
}

static core_str_t ends_path(const char *start, core_str_t thing) {
    core_buf_t out;
    if (!core_buf_init(&out, ends_address, sizeof ends_address)) return (core_str_t){0};
    core_buf_put_str(&out, core_str_from_cstr(start));
    core_buf_put_str(&out, thing);
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static ends_thing ends_article(const press_ends_from *from, const json_value_t *args, const face_day_ask *asker) {
    face_day_ask ask = *asker;
    char digits[24];
    core_buf_t number;
    int64_t article = 0;
    if (!json_get_i64(json_obj_get(args, core_str_from_cstr("article")), &article) || article <= 0) return (ends_thing){0};
    if (from->is_off("knowhow") || !core_buf_init(&number, digits, sizeof digits)) return (ends_thing){0};
    core_buf_put_u64(&number, (uint64_t)article);
    ask.after = core_buf_str(&number);
    core_str_t title = face_knowhow_title(&from->days, &ask);
    if (title.len == 0) return (ends_thing){0};
    return (ends_thing){.address = ends_path("/knowhow/", ask.after), .title = title};
}

static ends_thing ends_post(const press_ends_from *from, const json_value_t *args, const face_day_ask *asker) {
    face_day_ask ask = *asker;
    if (!json_get_str(json_obj_get(args, core_str_from_cstr("post_id")), &ask.after) || from->is_off("posts")) return (ends_thing){0};
    core_str_t title = face_posts_title(&from->days, &ask, ends_post_title);
    if (title.len == 0) return (ends_thing){0};
    return (ends_thing){.address = ends_path("/posts/", ask.after), .title = title};
}

static ends_thing ends_thing_of(const press_ends_from *from, const press_row *row, const face_day_ask *asker) {
    core_arena_t arena;
    const json_value_t *args = NULL;
    core_str_t text = {.ptr = (const char *)row->args, .len = row->args_bytes};
    if (row->args_left_out != 0 || row->args_bytes > sizeof row->args) return (ends_thing){0};
    if (!core_arena_init(&arena, ends_arena_bytes, sizeof ends_arena_bytes)) return (ends_thing){0};
    if (json_parse(&arena, text, NULL, &args, NULL) != JSON_OK) return (ends_thing){0};
    if (row->family == FRONT_PRESS_KNOWHOW) return ends_article(from, args, asker);
    return row->family == FRONT_PRESS_POSTING ? ends_post(from, args, asker) : (ends_thing){0};
}

static void ends_entry(json_writer_t *writer, const press_ends_from *from, core_str_t signs, const face_day_ask *asker) {
    uint8_t number[PRESS_NUMBER_BYTES];
    const press_row *row = NULL;
    ends_number(signs, number);
    press_status status = press_was(from->book, number, asker->person, &row);
    core_str_t told = row == NULL ? (core_str_t){0} : (core_str_t){.ptr = row->told, .len = row->told_bytes};
    const char *words = press_words(row == NULL ? 0 : row->family, row == NULL ? 0 : row->action, status, told);
    json_w_begin_object(writer);
    ends_member(writer, "number", signs);
    ends_member(writer, "outcome", core_str_from_cstr(ends_outcomes[status]));
    ends_member(writer, "words", core_str_from_cstr(words));
    ends_thing thing = row == NULL ? (ends_thing){0} : ends_thing_of(from, row, asker);
    if (thing.address.len > 0) {
        ends_member(writer, "address", thing.address);
        ends_member(writer, "title", ends_cut(thing.title));
    }
    json_w_end_object(writer);
}

static void ends_list(json_writer_t *writer, const press_ends_from *from, core_str_t was, const face_day_ask *asker) {
    core_str_t rest = was;
    bool more = was.len > 0;
    if (!more) return;
    json_w_key(writer, core_str_from_cstr("was"));
    json_w_begin_array(writer);
    while (more) {
        core_str_t head = {0};
        core_str_t tail = {0};
        more = core_str_split_once(rest, core_str_from_cstr("."), &head, &tail);
        ends_entry(writer, from, more ? head : rest, asker);
        rest = tail;
    }
    json_w_end_array(writer);
}

void press_ends_write(core_buf_t *out, const press_ends_from *from, core_str_t was, const face_day_ask *asker) {
    if (was.len == 0 && (!from->press_on || asker->person == 0)) return;
    if (!json_w_init(&ends_writer, out)) return;
    json_w_begin_object(&ends_writer);
    ends_put_mark(&ends_writer, from->audience, asker->person);
    ends_list(&ends_writer, from, was, asker);
    json_w_end_object(&ends_writer);
    if (!json_w_done(&ends_writer)) core_buf_truncate(out, 0);
}

bool press_ends_splice(core_buf_t *lines, size_t most, core_str_t ends) {
    core_str_t all = core_buf_str(lines);
    const char *end = all.len == 0 ? NULL : memchr(all.ptr, '\n', all.len);
    size_t head = end == NULL ? 0 : (size_t)(end - all.ptr);
    if (ends.len < 3 || head < 2 || all.ptr[head - 1u] != '}') return false;
    if (all.len > sizeof ends_kept || ends.len > most || all.len > most - ends.len + 1u) return false;
    memcpy(ends_kept, all.ptr, all.len);
    core_buf_truncate(lines, head - 1u);
    core_buf_put_char(lines, ',');
    core_buf_put(lines, ends.ptr + 1, ends.len - 1u);
    core_buf_put(lines, ends_kept + head, all.len - head);
    return true;
}
