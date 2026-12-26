#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

enum {
    SIDES_KIT_NOW = 1798156800,
    SIDES_KIT_TIME = 1798000000,
    SIDES_KIT_ITEMS = 32,
    SIDES_KIT_LINE_BYTES = 16384,
    SIDES_KIT_SAID_BYTES = 8192
};

const laketickets_sides_kit_face laketickets_sides_kit_usual = {"open", "t", laketickets_kit_work, NULL, "", 1, 0};

static const char sides_kit_hex[] = "0123456789abcdef";

static laketickets_sides sides_kit_state;
static char sides_kit_lines[SIDES_KIT_ITEMS][SIDES_KIT_LINE_BYTES];
static uint32_t sides_kit_lengths[SIDES_KIT_ITEMS];
static uint32_t sides_kit_count;
static uint64_t sides_kit_made_at[2];
static uint32_t sides_kit_extra[2];
static const char *sides_kit_custom_head[2];
static char sides_kit_head_buf[512];
static char sides_kit_said_buf[SIDES_KIT_SAID_BYTES];
static core_buf_t sides_kit_out;
static char sides_kit_row_buf[LAKETICKETS_SIDES_LINE_BYTES];
static char sides_kit_rows_buf[SIDES_KIT_SAID_BYTES];
static core_buf_t sides_kit_rows;

static void write_hex(const uint8_t digest[SHA256_BYTES], core_buf_t *out) {
    for (uint32_t index = 0; index < SHA256_BYTES; index++) {
        core_buf_put_char(out, sides_kit_hex[(digest[index] >> 4) & 15u]);
        core_buf_put_char(out, sides_kit_hex[digest[index] & 15u]);
    }
}

static void write_waits(json_writer_t *writer, const char *waits) {
    core_str_t rest = core_str_from_cstr(waits == NULL ? "" : waits);
    json_w_key(writer, (core_str_t){"waits_for", 9});
    json_w_begin_array(writer);
    while (rest.len > 0) {
        core_str_t part;
        if (!core_str_split_once(rest, (core_str_t){" ", 1}, &part, &rest)) rest = (core_str_t){NULL, 0};
        if (part.len > 0) json_w_string(writer, part);
    }
    json_w_end_array(writer);
}

static void write_face(json_writer_t *writer, const laketickets_sides_kit_face *face) {
    uint8_t digest[SHA256_BYTES];
    char hex_buf[SHA256_BYTES * 2 + 1];
    core_buf_t hex;
    const char *body = face->body == NULL ? "" : face->body;
    (void)sha256_of(body, strlen(body), digest);
    (void)core_buf_init(&hex, hex_buf, sizeof hex_buf);
    write_hex(digest, &hex);
    json_w_begin_object(writer);
    json_w_key(writer, (core_str_t){"state", 5});
    json_w_string(writer, core_str_from_cstr(face->state));
    json_w_key(writer, (core_str_t){"title", 5});
    json_w_string(writer, core_str_from_cstr(face->title));
    json_w_key(writer, (core_str_t){"sha256", 6});
    json_w_string(writer, core_buf_str(&hex));
    json_w_key(writer, (core_str_t){"parent", 6});
    if (face->parent == NULL) json_w_null(writer);
    else json_w_string(writer, core_str_from_cstr(face->parent));
    write_waits(writer, face->waits);
    json_w_key(writer, (core_str_t){"boxes_open", 10});
    json_w_u64(writer, face->open);
    json_w_key(writer, (core_str_t){"boxes_ticked", 12});
    json_w_u64(writer, face->ticked);
    json_w_end_object(writer);
}

void laketickets_sides_kit_begin(void) {
    laketickets_kit_begin();
    sides_kit_count = 0;
    sides_kit_made_at[0] = SIDES_KIT_NOW;
    sides_kit_made_at[1] = SIDES_KIT_NOW;
    sides_kit_extra[0] = 0;
    sides_kit_extra[1] = 0;
    sides_kit_custom_head[0] = NULL;
    sides_kit_custom_head[1] = NULL;
}

static void write_item_meta(json_writer_t *writer, uint32_t number, uint64_t item, bool is_closed) {
    json_w_key(writer, (core_str_t){"project", 7});
    json_w_string(writer, (core_str_t){"amber", 5});
    json_w_key(writer, (core_str_t){"number", 6});
    if (number == 0) json_w_null(writer);
    else json_w_u64(writer, number);
    json_w_key(writer, (core_str_t){"item", 4});
    json_w_u64(writer, item);
    json_w_key(writer, (core_str_t){"made", 4});
    json_w_u64(writer, SIDES_KIT_TIME);
    json_w_key(writer, (core_str_t){"changed", 7});
    json_w_u64(writer, SIDES_KIT_TIME);
    json_w_key(writer, (core_str_t){"closed", 6});
    if (is_closed) json_w_u64(writer, SIDES_KIT_TIME);
    else json_w_null(writer);
}

void laketickets_sides_kit_item(uint32_t number, uint64_t item, const laketickets_sides_kit_face *now,
                                const laketickets_sides_kit_face *was) {
    core_buf_t buffer;
    json_writer_t writer;
    if (sides_kit_count >= SIDES_KIT_ITEMS) return;
    if (!core_buf_init(&buffer, sides_kit_lines[sides_kit_count], SIDES_KIT_LINE_BYTES)) return;
    if (!json_w_init(&writer, &buffer)) return;
    json_w_begin_object(&writer);
    write_item_meta(&writer, number, item, strcmp(now->state, "closed") == 0);
    json_w_key(&writer, (core_str_t){"now", 3});
    write_face(&writer, now);
    json_w_key(&writer, (core_str_t){"was", 3});
    if (was == NULL) json_w_null(&writer);
    else write_face(&writer, was);
    json_w_end_object(&writer);
    if (json_w_done(&writer) && !core_buf_overflow(&buffer)) {
        sides_kit_lengths[sides_kit_count++] = (uint32_t)core_buf_len(&buffer);
    }
}

void laketickets_sides_kit_raw(const char *line) {
    core_str_t text = core_str_from_cstr(line);
    if (sides_kit_count >= SIDES_KIT_ITEMS || text.len >= SIDES_KIT_LINE_BYTES) return;
    memcpy(sides_kit_lines[sides_kit_count], text.ptr, text.len);
    sides_kit_lengths[sides_kit_count++] = (uint32_t)text.len;
}

void laketickets_sides_kit_made(laketickets_side side, uint64_t made) {
    sides_kit_made_at[side] = made;
}

void laketickets_sides_kit_more(laketickets_side side, uint32_t more) {
    sides_kit_extra[side] = more;
}

void laketickets_sides_kit_head(laketickets_side side, const char *line) {
    sides_kit_custom_head[side] = line;
}

static void put_first_columns(core_str_t row, core_buf_t *out) {
    uint32_t tabs = 0;
    for (size_t pos = 0; pos < row.len; pos++) {
        if (row.ptr[pos] == '\t' && ++tabs == 3) return;
        core_buf_put_char(out, row.ptr[pos] == '\t' ? ' ' : row.ptr[pos]);
    }
}

static bool say_difference(void *context, const laketickets_difference *difference) {
    core_buf_t row;
    (void)context;
    (void)core_buf_init(&row, sides_kit_row_buf, sizeof sides_kit_row_buf);
    if (!laketickets_put_difference(sides_kit_state.book, difference, &row)) return false;
    core_buf_put_str(&sides_kit_rows, core_buf_str(&row));
    if (core_buf_len(&sides_kit_out) > 0) core_buf_put_str(&sides_kit_out, (core_str_t){"; ", 2});
    put_first_columns(core_buf_str(&row), &sides_kit_out);
    return true;
}

static core_str_t build_head(laketickets_side side, uint32_t base_count) {
    core_buf_t buffer;
    json_writer_t writer;
    if (sides_kit_custom_head[side] != NULL) return core_str_from_cstr(sides_kit_custom_head[side]);
    if (!core_buf_init(&buffer, sides_kit_head_buf, sizeof sides_kit_head_buf)) return (core_str_t){NULL, 0};
    if (!json_w_init(&writer, &buffer)) return (core_str_t){NULL, 0};
    json_w_begin_object(&writer);
    json_w_key(&writer, (core_str_t){"made", 4});
    json_w_u64(&writer, sides_kit_made_at[side]);
    json_w_key(&writer, (core_str_t){"projects", 8});
    json_w_begin_array(&writer);
    json_w_begin_object(&writer);
    json_w_key(&writer, (core_str_t){"name", 4});
    json_w_string(&writer, (core_str_t){"amber", 5});
    json_w_key(&writer, (core_str_t){"count", 5});
    json_w_u64(&writer, (uint64_t)base_count + sides_kit_extra[side]);
    json_w_end_object(&writer);
    json_w_end_array(&writer);
    json_w_end_object(&writer);
    return json_w_done(&writer) ? core_buf_str(&buffer) : (core_str_t){NULL, 0};
}

static const char *code_word(laketickets_sides_code code) {
    if (code == LAKETICKETS_SIDES_OLD) return "old";
    if (code == LAKETICKETS_SIDES_AHEAD) return "ahead";
    if (code == LAKETICKETS_SIDES_CUT) return "cut";
    if (code == LAKETICKETS_SIDES_MISSING) return "missing";
    if (code == LAKETICKETS_SIDES_STOPPED) return "stopped";
    return "broken";
}

const char *laketickets_sides_kit_run(void) {
    const laketickets_book *book = laketickets_kit_book();
    laketickets_sides_code code;
    (void)core_buf_init(&sides_kit_out, sides_kit_said_buf, sizeof sides_kit_said_buf);
    (void)core_buf_init(&sides_kit_rows, sides_kit_rows_buf, sizeof sides_kit_rows_buf);
    laketickets_sides_start(&sides_kit_state, book, SIDES_KIT_NOW);
    sides_kit_state.say = say_difference;
    code = laketickets_sides_head(&sides_kit_state, LAKETICKETS_HERE, build_head(LAKETICKETS_HERE, book->counts[0].listed));
    if (code == LAKETICKETS_SIDES_FINE) {
        code = laketickets_sides_head(&sides_kit_state, LAKETICKETS_THERE, build_head(LAKETICKETS_THERE, sides_kit_count));
    }
    for (uint32_t index = 0; code == LAKETICKETS_SIDES_FINE && index < sides_kit_count; index++) {
        code = laketickets_sides_item(&sides_kit_state, (core_str_t){sides_kit_lines[index], sides_kit_lengths[index]});
    }
    if (code == LAKETICKETS_SIDES_FINE) code = laketickets_sides_finish(&sides_kit_state);
    return code == LAKETICKETS_SIDES_FINE ? core_buf_cstr(&sides_kit_out) : code_word(code);
}

const char *laketickets_sides_kit_said(void) {
    (void)laketickets_kit_said(false);
    return laketickets_sides_kit_run();
}

const char *laketickets_sides_kit_rows(void) {
    return core_buf_cstr(&sides_kit_rows);
}

const laketickets_sides *laketickets_sides_kit_sides(void) {
    return &sides_kit_state;
}
