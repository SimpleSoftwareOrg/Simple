#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

enum {
    KIT_ELEMENTS = 64,
    KIT_ELEMENT_BYTES = 16384,
    KIT_TEXT_BYTES = 262144,
    KIT_SAID_BYTES = 8192,
    KIT_REASONS = 14
};

const char laketickets_kit_work[] = "## Goal\na\n## Done when\n- [ ] b\n";

static const char *const kit_futures[] = {"look", "tree", "part", "task", "note"};
static const char *const kit_reasons[KIT_REASONS] = {
    "unreadable",    "too long",       "twice",          "ring",          "parent ring",    "two parents",  "cut",
    "parent closed", "parent missing", "parent not given", "order missing", "order not given", "no goal",      "no done when",
};

static laketickets_book kit_book;
static char kit_elements[KIT_ELEMENTS][KIT_ELEMENT_BYTES];
static uint32_t kit_lengths[KIT_ELEMENTS];
static uint32_t kit_count;
static char kit_text[KIT_TEXT_BYTES];
static char kit_said[KIT_SAID_BYTES];
static char kit_line[LAKETICKETS_LINE_BYTES];

size_t laketickets_kit_feed(void *context, char *place, size_t room) {
    laketickets_kit_slice *slice = (laketickets_kit_slice *)context;
    size_t left = slice->text.len - slice->pos;
    size_t take = left < room ? left : room;
    if (slice->step > 0 && take > slice->step) take = slice->step;
    if (take > 0) memcpy(place, slice->text.ptr + slice->pos, take);
    slice->pos += take;
    return take;
}

laketickets_code laketickets_kit_read_text(laketickets_book *book, uint32_t project, core_str_t text, size_t step) {
    laketickets_kit_slice slice = {text, 0, step};
    laketickets_source source = {laketickets_kit_feed, &slice};
    return laketickets_read(book, project, &source);
}

uint32_t laketickets_kit_place(const laketickets_book *book, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint32_t index = 0; index < book->project_count; index++) {
        if (core_str_eq(book->projects[index].name, wanted)) return index;
    }
    return UINT32_MAX;
}

static void kit_reset_book(void) {
    laketickets_project project = {core_str_from_cstr("amber"), core_str_from_cstr("demo/amber"), 0, false};
    uint32_t line = 0;
    laketickets_start(&kit_book);
    (void)laketickets_add_project(&kit_book, &project);
    (void)laketickets_add_members(&kit_book, core_str_from_cstr("rosa\n"), &line);
}

void laketickets_kit_begin(void) {
    kit_count = 0;
    kit_reset_book();
}

static void kit_add_object(uint32_t number, const char *state, const char *title, const char *body) {
    core_buf_t buffer;
    json_writer_t writer;
    if (kit_count >= KIT_ELEMENTS || !core_buf_init(&buffer, kit_elements[kit_count], KIT_ELEMENT_BYTES)) return;
    if (!json_w_init(&writer, &buffer)) return;
    json_w_begin_object(&writer);
    json_w_key(&writer, (core_str_t){"number", 6});
    json_w_u64(&writer, number);
    json_w_key(&writer, (core_str_t){"state", 5});
    json_w_string(&writer, core_str_from_cstr(state));
    json_w_key(&writer, (core_str_t){"title", 5});
    json_w_string(&writer, core_str_from_cstr(title));
    json_w_key(&writer, (core_str_t){"body", 4});
    if (body == NULL) {
        json_w_null(&writer);
    } else {
        json_w_string(&writer, core_str_from_cstr(body));
    }
    json_w_key(&writer, (core_str_t){"author", 6});
    json_w_begin_object(&writer);
    json_w_key(&writer, (core_str_t){"login", 5});
    json_w_string(&writer, (core_str_t){"rosa", 4});
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    if (json_w_done(&writer) && !core_buf_overflow(&buffer)) kit_lengths[kit_count++] = (uint32_t)core_buf_len(&buffer);
}

void laketickets_kit_ticket(uint32_t number, const char *state, const char *body) {
    kit_add_object(number, state, "t", body);
}

void laketickets_kit_titled(uint32_t number, const char *title, const char *body) {
    kit_add_object(number, "OPEN", title, body);
}

void laketickets_kit_raw(const char *element) {
    core_str_t text = core_str_from_cstr(element);
    if (kit_count >= KIT_ELEMENTS || text.len >= KIT_ELEMENT_BYTES) return;
    memcpy(kit_elements[kit_count], text.ptr, text.len);
    kit_lengths[kit_count++] = (uint32_t)text.len;
}

void laketickets_kit_broken(void) {
    laketickets_kit_raw("5");
    laketickets_kit_raw("{}");
    laketickets_kit_raw("{\"number\":0,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":1.5,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":4294967296,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":7,\"state\":\"MERGED\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":8,\"state\":\"OPEN\",\"title\":\"t\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":9,\"state\":\"OPEN\",\"title\":7,\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":10,\"state\":\"OPEN\",\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":4294967295,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{\"login\":\"rosa\"}}");
}

static core_str_t kit_build_list(bool from_behind) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, kit_text, sizeof kit_text)) return (core_str_t){NULL, 0};
    core_buf_put_char(&buffer, '[');
    for (uint32_t index = 0; index < kit_count; index++) {
        uint32_t slot = from_behind ? kit_count - 1 - index : index;
        if (index > 0) core_buf_put_char(&buffer, ',');
        core_buf_put(&buffer, kit_elements[slot], kit_lengths[slot]);
    }
    core_buf_put_char(&buffer, ']');
    return core_buf_overflow(&buffer) ? (core_str_t){NULL, 0} : core_buf_str(&buffer);
}

static laketickets_code kit_run(bool from_behind) {
    laketickets_code code;
    kit_reset_book();
    code = laketickets_kit_read_text(&kit_book, 0, kit_build_list(from_behind), 7);
    if (code == LAKETICKETS_DONE) laketickets_finish(&kit_book);
    return code;
}

void laketickets_kit_json(bool from_behind, core_buf_t *lines) {
    core_buf_t line;
    if (kit_run(from_behind) != LAKETICKETS_DONE) return;
    for (uint32_t index = 0; index < kit_book.row_count; index++) {
        if (!core_buf_init(&line, kit_line, sizeof kit_line)) return;
        if (!laketickets_put_json(&kit_book, index, &line)) return;
        core_buf_put_str(lines, core_buf_str(&line));
    }
}

static void kit_put_row(const laketickets_row *row, core_buf_t *out) {
    bool first = true;
    uint32_t shown = row->ring_length < LAKETICKETS_RING_MOST ? row->ring_length : LAKETICKETS_RING_MOST;
    core_buf_put_u64(out, row->number);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(kit_futures[row->becomes]));
    for (uint32_t bit = 0; row->look != 0 && bit < KIT_REASONS; bit++) {
        if ((row->look & (1u << bit)) == 0) continue;
        core_buf_put_str(out, first ? (core_str_t){"[", 1} : (core_str_t){", ", 2});
        core_buf_put_str(out, core_str_from_cstr(kit_reasons[bit]));
        first = false;
    }
    if (row->look != 0) core_buf_put_char(out, ']');
    if (row->ring_length == 0) return;
    core_buf_put_char(out, '(');
    for (uint32_t index = 0; index < shown; index++) {
        if (index > 0) core_buf_put_char(out, '>');
        core_buf_put_u64(out, kit_book.rows[row->ring[index]].number);
    }
    core_buf_put_char(out, ')');
    core_buf_put_u64(out, row->ring_length);
}

const char *laketickets_kit_said(bool from_behind) {
    core_buf_t out;
    if (!core_buf_init(&out, kit_said, sizeof kit_said)) return "";
    if (kit_run(from_behind) != LAKETICKETS_DONE) return "ERROR";
    for (uint32_t index = 0; index < kit_book.row_count; index++) {
        if (index > 0) core_buf_put_str(&out, (core_str_t){"; ", 2});
        kit_put_row(&kit_book.rows[index], &out);
    }
    return core_buf_cstr(&out);
}

laketickets_book *laketickets_kit_book(void) {
    return &kit_book;
}
