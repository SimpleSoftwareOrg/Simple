#include "apps/club/clubd/press_ends/press_ends.h"

#include <string.h>

#include "apps/club/clubd/press_words/press_words.h"
#include "apps/club/face/face_collect_knowhow.h"
#include "apps/club/face/face_collect_posts.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/fmt/jnum/jnum.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/front/system/front_press.h"

enum {
    ENDS_AUDIENCE_BYTES = 128,
    ENDS_PERSON_BYTES = 4,
    ENDS_INPUT_BYTES = 160,
    ENDS_NIBBLES = 16,
    ENDS_ADDRESS_BYTES = 80,
    ENDS_VALUE_BYTES = 72,
    ENDS_ARTICLE_BYTES = 24,
    ENDS_BRACES = 2,
    ENDS_MIN_JSON_BYTES = 3,
    ENDS_MIN_HEAD_BYTES = 2,
    ENDS_BYTE_BITS = 8,
    ENDS_SIGNS = 2,
    ENDS_UTF8_TAIL_MASK = 0xC0,
    ENDS_UTF8_TAIL = 0x80
};

typedef struct ends_thing {
    core_str_t address;
    core_str_t title;
    char address_room[ENDS_ADDRESS_BYTES];
    char title_room[POSTING_SHEETS_TITLE_BYTES];
} ends_thing;

typedef struct ends_value {
    const char *name;
    jpull_kind_t kind;
    uint32_t len;
    uint32_t found;
    char text[ENDS_VALUE_BYTES];
} ends_value;

typedef struct ends_spot {
    uint32_t depth;
    bool in_object;
    bool is_next;
} ends_spot;

static const char ENDS_LABEL[] = "clubd press mark\n";
static const char ENDS_DIGITS[] = "0123456789abcdef";
static const char ENDS_WITH[] = "with=press";

static const char *const ends_outcomes[] = {
    [PRESS_STATUS_UNKNOWN] = "unknown", [PRESS_STATUS_DONE] = "done", [PRESS_STATUS_REFUSED] = "refused",
    [PRESS_STATUS_NOT_KNOWN] = "unknown", [PRESS_STATUS_WAITS] = "waits", [PRESS_STATUS_OPEN] = "open"};

static bool ends_mark(core_str_t audience, uint32_t person, uint8_t mark[PRESS_ENDS_MARK_BYTES]) {
    unsigned char input[ENDS_INPUT_BYTES];
    uint8_t digest[SHA256_BYTES];
    size_t label = sizeof ENDS_LABEL - 1u;
    if (person == 0 || audience.len > ENDS_AUDIENCE_BYTES) return false;
    memcpy(input, ENDS_LABEL, label);
    if (audience.len > 0) memcpy(input + label, audience.ptr, audience.len);
    for (uint32_t place = 0; place < ENDS_PERSON_BYTES; place++) {
        input[label + audience.len + place] = person >> (place * (uint32_t)ENDS_BYTE_BITS) & UINT8_MAX;
    }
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

bool press_ends_signs(core_str_t audience, uint32_t person, core_buf_t *signs) {
    uint8_t mark[PRESS_ENDS_MARK_BYTES];
    if (!ends_mark(audience, person, mark)) return false;
    for (size_t place = 0; place < sizeof mark; place++) {
        core_buf_put_char(signs, ENDS_DIGITS[mark[place] / ENDS_NIBBLES]);
        core_buf_put_char(signs, ENDS_DIGITS[mark[place] % ENDS_NIBBLES]);
    }
    return !core_buf_overflow(signs);
}

static void ends_put_mark(json_writer_t *writer, core_str_t audience, uint32_t person) {
    char room[PRESS_ENDS_SIGNS_ROOM];
    core_buf_t signs;
    const bool known = core_buf_init(&signs, room, sizeof room) && press_ends_signs(audience, person, &signs);
    ends_member(writer, "me", known ? core_buf_str(&signs) : core_str_from_cstr(""));
}

static uint8_t ends_nibble(char sign) {
    const char *found = memchr(ENDS_DIGITS, sign, ENDS_NIBBLES);
    return found == NULL ? 0 : core_at_most_u8((uint64_t)(found - ENDS_DIGITS), ENDS_NIBBLES - 1u);
}

static void ends_number(core_str_t signs, uint8_t number[PRESS_NUMBER_BYTES]) {
    for (size_t place = 0; place < PRESS_NUMBER_BYTES; place++) {
        uint32_t value = (uint32_t)ends_nibble(signs.ptr[place * ENDS_SIGNS]) * ENDS_NIBBLES + ends_nibble(signs.ptr[place * ENDS_SIGNS + 1u]);
        number[place] = core_at_most_u8(value, UINT8_MAX);
    }
}

static core_str_t ends_cut(core_str_t title) {
    size_t len = title.len;
    if (len <= PRESS_ENDS_TITLE_BYTES) return title;
    len = PRESS_ENDS_TITLE_BYTES;
    while (len > 0 && ((unsigned char)title.ptr[len] & ENDS_UTF8_TAIL_MASK) == ENDS_UTF8_TAIL) len--;
    return (core_str_t){.ptr = title.ptr, .len = len};
}

static core_str_t ends_path(ends_thing *thing, const char *start, core_str_t number) {
    core_buf_t out;
    CORE_BUF_START(&out, thing->address_room);
    core_buf_put_str(&out, core_str_from_cstr(start));
    core_buf_put_str(&out, number);
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static void ends_take(ends_value *value, const jpull_tok_t *token) {
    value->found++;
    if (token->kind != value->kind || token->overlong || token->text.len == 0 || token->text.len > sizeof value->text) return;
    memcpy(value->text, token->text.ptr, token->text.len);
    value->len = token->text.len & UINT32_MAX;
}

static uint32_t ends_depth(uint32_t depth, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) return depth + 1u;
    return kind == JP_END_OBJ || kind == JP_END_ARR ? depth - 1u : depth;
}

static void ends_step(ends_spot *spot, const jpull_tok_t *token, ends_value *value) {
    if (spot->is_next) ends_take(value, token);
    if (spot->depth == 0) spot->in_object = token->kind == JP_BEGIN_OBJ;
    spot->depth = ends_depth(spot->depth, token->kind);
    spot->is_next = spot->in_object && spot->depth == 1u && token->kind == JP_KEY && core_str_eq(token->text, core_str_from_cstr(value->name));
}

static bool ends_walk(jpull_t *reader, ends_value *value) {
    ends_spot spot = {0};
    jpull_tok_t token;
    for (jpull_kind_t kind = jpull_next(reader, &token); kind != JP_END; kind = jpull_next(reader, &token)) {
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        ends_step(&spot, &token, value);
    }
    return value->found == 1u && value->len > 0;
}

__attribute__((noinline)) static bool ends_read(const press_row *row, ends_value *value) {
    jpull_t reader;
    char room[ENDS_VALUE_BYTES];
    jpull_limits_t limits = jpull_limits_default();
    limits.skip_overlong = true;
    if (row->args_left_out != 0 || row->args_bytes > sizeof row->args) return false;
    if (!jpull_init(&reader, room, sizeof room, &limits)) return false;
    return jpull_feed(&reader, (core_str_t){.ptr = (const char *)row->args, .len = row->args_bytes}, true) && ends_walk(&reader, value);
}

static void ends_article(ends_thing *thing, const press_ends_from *from, const press_row *row, const face_day_ask *asker) {
    face_day_ask ask = *asker;
    ends_value value = {.name = "article", .kind = JP_NUMBER};
    char digits[ENDS_ARTICLE_BYTES];
    core_buf_t number;
    int64_t article = 0;
    if (from->is_off(from->closed, "knowhow") || !ends_read(row, &value)) return;
    if (!jnum_to_i64((core_str_t){.ptr = value.text, .len = value.len}, &article) || article <= 0) return;
    CORE_BUF_START(&number, digits);
    core_buf_put_u64(&number, (uint64_t)article);
    ask.after = core_buf_str(&number);
    thing->title = face_knowhow_title(&from->days, &ask);
    if (thing->title.len > 0) thing->address = ends_path(thing, "/knowhow/", ask.after);
}

static void ends_post(ends_thing *thing, const press_ends_from *from, const press_row *row, const face_day_ask *asker) {
    face_day_ask ask = *asker;
    ends_value value = {.name = "post_id", .kind = JP_STRING};
    if (from->is_off(from->closed, "posts") || !ends_read(row, &value)) return;
    ask.after = (core_str_t){.ptr = value.text, .len = value.len};
    thing->title = face_posts_title(&from->days, &ask, thing->title_room);
    if (thing->title.len > 0) thing->address = ends_path(thing, "/posts/", ask.after);
}

__attribute__((noinline)) static void ends_look_up(ends_thing *thing, const press_ends_from *from, const press_row *row, const face_day_ask *asker) {
    thing->address = (core_str_t){0};
    thing->title = (core_str_t){0};
    if (row == NULL) return;
    if (row->family == FRONT_PRESS_KNOWHOW) ends_article(thing, from, row, asker);
    else if (row->family == FRONT_PRESS_POSTING) ends_post(thing, from, row, asker);
}

__attribute__((noinline)) static void ends_entry(json_writer_t *writer, const press_ends_from *from, core_str_t signs, const face_day_ask *asker) {
    uint8_t number[PRESS_NUMBER_BYTES];
    const press_row *row = NULL;
    ends_thing thing;
    ends_number(signs, number);
    press_status status = press_was(from->book, number, asker->person, &row);
    core_str_t told = row == NULL ? (core_str_t){0} : (core_str_t){.ptr = row->told, .len = row->told_bytes};
    const char *words = press_words(row == NULL ? 0 : row->family, row == NULL ? 0 : row->action, status, told);
    json_w_begin_object(writer);
    ends_member(writer, "number", signs);
    ends_member(writer, "outcome", core_str_from_cstr(ends_outcomes[status]));
    ends_member(writer, "words", core_str_from_cstr(words));
    ends_look_up(&thing, from, row, asker);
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
    json_writer_t writer;
    if (was.len == 0 && (!from->press_on || asker->person == 0)) return;
    if (!json_w_init(&writer, out)) return;
    json_w_begin_object(&writer);
    ends_put_mark(&writer, from->audience, asker->person);
    ends_list(&writer, from, was, asker);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) core_buf_truncate(out, 0);
}

static size_t ends_head_len(core_str_t all) {
    const char *end = all.len == 0 ? NULL : memchr(all.ptr, '\n', all.len);
    return end == NULL ? 0 : (size_t)(end - all.ptr);
}

bool press_ends_fit(const core_buf_t *lines, size_t most, core_str_t ends) {
    core_str_t all = core_buf_str(lines);
    size_t head = ends_head_len(all);
    if (ends.len < ENDS_MIN_JSON_BYTES || head < ENDS_MIN_HEAD_BYTES || all.ptr[head - 1u] != '}') return false;
    return all.len <= PAGESERVE_TEXT_BYTES && ends.len <= most && all.len <= most - ends.len + 1u;
}

core_str_t press_ends_person(core_str_t ends) {
    static const char start[] = "{\"me\":\"";
    const size_t before = sizeof start - 1u;
    if (ends.len <= before || memcmp(ends.ptr, start, before) != 0) return (core_str_t){0};
    const char *quote = memchr(ends.ptr + before, '"', ends.len - before);
    size_t len = quote == NULL ? 0 : (size_t)(quote - ends.ptr) + ENDS_BRACES;
    return (core_str_t){.ptr = ends.ptr, .len = len <= ends.len ? len : 0};
}

void press_ends_splice(core_buf_t *lines, core_str_t ends) {
    size_t head = ends_head_len(core_buf_str(lines));
    core_buf_insert(lines, head - 1u, ends.ptr + 1, ends.len - ENDS_BRACES);
    core_buf_insert(lines, head - 1u, ",", 1u);
}

bool press_ends_goes_with(core_str_t *from) {
    const size_t with = sizeof ENDS_WITH - 1u;
    if (from->len <= with || memcmp(from->ptr + from->len - with, ENDS_WITH, with) != 0) return false;
    const size_t before = from->len - with - 1u;
    if (from->ptr[before] != '?' && from->ptr[before] != ',') return false;
    from->len = before;
    return true;
}

bool press_ends_is_open(const press_book *book, uint32_t person, core_str_t was) {
    uint8_t number[PRESS_NUMBER_BYTES];
    const press_row *row = NULL;
    if (was.len < sizeof number * ENDS_SIGNS) return false;
    ends_number(was, number);
    const press_status status = press_was(book, number, person, &row);
    return status == PRESS_STATUS_UNKNOWN || status == PRESS_STATUS_OPEN;
}
