#include "lib/fmt/jw/jw.h"
#include "tools/lake/tickets/laketickets.h"

enum { LAKETICKETS_REASON_COUNT = 14, LAKETICKETS_SHORT_HEX = 6 };

static const char *const future_names[] = {"look", "tree", "part", "task", "note"};
static const char *const state_names[] = {"open", "closed", "missing", "not given"};
static const char *const reason_names[LAKETICKETS_REASON_COUNT] = {
    "unreadable",     "too long",       "twice",           "ring",          "parent ring",    "two parents",  "cut",
    "parent closed",  "parent missing", "parent not given", "order missing", "order not given", "no goal",      "no done when",
};

static const char *const fault_names[] = {"", "cannot read ", "no whole JSON list in ", "too many tickets, stopped in "};

static const char table_head[] = "project\tnumber\tbecomes\tlook\torigin\tsight\tmain\tparent\twaits for\t"
                                 "ring\tticked\tgoal\tdone when\tlength\tsha256\ttitle\n";
static const char hex_digits[] = "0123456789abcdef";

static void put_name(const laketickets_book *book, uint32_t project, uint32_t number, core_buf_t *out) {
    if (project == UINT32_MAX) {
        core_buf_put_char(out, '?');
    } else {
        core_buf_put_str(out, book->projects[project].name);
    }
    core_buf_put_char(out, '#');
    core_buf_put_u64(out, number);
}

static void put_hex(const uint8_t *bytes, uint32_t count, core_buf_t *out) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_char(out, hex_digits[(bytes[index] >> 4) & 15u]);
        core_buf_put_char(out, hex_digits[bytes[index] & 15u]);
    }
}

static void put_reasons_text(uint32_t look, core_buf_t *out) {
    bool first = true;
    for (uint32_t bit = 0; bit < LAKETICKETS_REASON_COUNT; bit++) {
        if ((look & (1u << bit)) == 0) continue;
        if (!first) core_buf_put_str(out, (core_str_t){", ", 2});
        core_buf_put_str(out, core_str_from_cstr(reason_names[bit]));
        first = false;
    }
}

static void put_ticket_state(const laketickets_book *book, const laketickets_tie *tie, core_buf_t *out) {
    put_name(book, tie->project, tie->number, out);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(state_names[tie->state]));
}

static void put_waits_text(const laketickets_book *book, const laketickets_row *row, core_buf_t *out) {
    bool first = true;
    for (uint32_t index = 0; index < row->tie_count; index++) {
        const laketickets_tie *tie = &book->ties[row->first_tie + index];
        if (tie->is_child) continue;
        if (!first) core_buf_put_str(out, (core_str_t){", ", 2});
        put_ticket_state(book, tie, out);
        first = false;
    }
}

static void put_ring_text(const laketickets_book *book, const laketickets_row *row, core_buf_t *out) {
    uint32_t shown = row->ring_length < LAKETICKETS_RING_MOST ? row->ring_length : LAKETICKETS_RING_MOST;
    for (uint32_t index = 0; index < shown; index++) {
        const laketickets_row *item = &book->rows[row->ring[index]];
        if (index > 0) core_buf_put_str(out, (core_str_t){" > ", 3});
        put_name(book, item->project, item->number, out);
    }
}

static void put_row_tail(const laketickets_row *row, core_buf_t *line) {
    core_buf_put_u64(line, row->boxes_ticked);
    core_buf_put_char(line, '/');
    core_buf_put_u64(line, row->boxes_ticked + row->boxes_open);
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(row->has_goal ? "yes\t" : "no\t"));
    core_buf_put_str(line, core_str_from_cstr(row->has_done ? "yes\t" : "no\t"));
    if (row->has_digest) core_buf_put_u64(line, row->length);
    core_buf_put_char(line, '\t');
    if (row->has_digest) put_hex(row->digest, LAKETICKETS_SHORT_HEX, line);
    core_buf_put_char(line, '\t');
    core_buf_put(line, row->title, row->title_length);
    core_buf_put_char(line, '\n');
}

void laketickets_put_fault(laketickets_code code, const char *path, core_buf_t *line) {
    if (code == LAKETICKETS_DONE) return;
    core_buf_put_str(line, core_str_from_cstr("tickets: "));
    core_buf_put_str(line, core_str_from_cstr(fault_names[code]));
    core_buf_put_str(line, core_str_from_cstr(path));
    core_buf_put_char(line, '\n');
}

void laketickets_put_head(core_buf_t *line) {
    core_buf_put(line, table_head, sizeof table_head - 1);
}

static void put_row_head(const laketickets_book *book, const laketickets_row *row, core_buf_t *line) {
    core_buf_put_str(line, book->projects[row->project].name);
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, row->number);
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(future_names[row->becomes]));
    core_buf_put_char(line, '\t');
    put_reasons_text(row->look, line);
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(row->is_user ? "user\t" : "foreign\t"));
    core_buf_put_str(line, core_str_from_cstr(book->projects[row->project].is_private ? "private\t" : "public\t"));
    core_buf_put_str(line, core_str_from_cstr(row->is_main ? "main\t" : "\t"));
}

bool laketickets_put_row(const laketickets_book *book, uint32_t row_index, core_buf_t *line) {
    const laketickets_row *row;
    if (book == NULL || line == NULL || row_index >= book->row_count) return false;
    row = &book->rows[row_index];
    put_row_head(book, row, line);
    if (row->has_parent) put_ticket_state(book, &row->parent, line);
    core_buf_put_char(line, '\t');
    put_waits_text(book, row, line);
    core_buf_put_char(line, '\t');
    put_ring_text(book, row, line);
    core_buf_put_char(line, '\t');
    put_row_tail(row, line);
    return !core_buf_overflow(line);
}

static void write_ticket_json(const laketickets_book *book, const laketickets_tie *tie, json_writer_t *writer) {
    char place[LAKETICKETS_NAME_BYTES + 16];
    core_buf_t text;
    if (!core_buf_init(&text, place, sizeof place)) return;
    put_name(book, tie->project, tie->number, &text);
    json_w_begin_object(writer);
    json_w_key(writer, (core_str_t){"ticket", 6});
    json_w_string(writer, core_buf_str(&text));
    json_w_key(writer, (core_str_t){"state", 5});
    json_w_string(writer, core_str_from_cstr(state_names[tie->state]));
    json_w_end_object(writer);
}

static void write_waits_json(const laketickets_book *book, const laketickets_row *row, json_writer_t *writer) {
    json_w_key(writer, (core_str_t){"waits_for", 9});
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < row->tie_count; index++) {
        if (!book->ties[row->first_tie + index].is_child) write_ticket_json(book, &book->ties[row->first_tie + index], writer);
    }
    json_w_end_array(writer);
}

static void write_lists_json(const laketickets_book *book, const laketickets_row *row, json_writer_t *writer) {
    char place[LAKETICKETS_NAME_BYTES + 16];
    core_buf_t text;
    uint32_t shown = row->ring_length < LAKETICKETS_RING_MOST ? row->ring_length : LAKETICKETS_RING_MOST;
    write_waits_json(book, row, writer);
    json_w_key(writer, (core_str_t){"ring", 4});
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < shown; index++) {
        const laketickets_row *item = &book->rows[row->ring[index]];
        if (!core_buf_init(&text, place, sizeof place)) return;
        put_name(book, item->project, item->number, &text);
        json_w_string(writer, core_buf_str(&text));
    }
    json_w_end_array(writer);
    json_w_key(writer, (core_str_t){"ring_length", 11});
    json_w_u64(writer, row->ring_length);
}

static void write_digest_json(const laketickets_row *row, json_writer_t *writer) {
    char hex[LAKETICKETS_DIGEST_BYTES * 2 + 1];
    core_buf_t text;
    json_w_key(writer, (core_str_t){"length", 6});
    if (row->has_digest) {
        json_w_u64(writer, row->length);
    } else {
        json_w_null(writer);
    }
    json_w_key(writer, (core_str_t){"sha256", 6});
    if (!row->has_digest || !core_buf_init(&text, hex, sizeof hex)) {
        json_w_null(writer);
        return;
    }
    put_hex(row->digest, LAKETICKETS_DIGEST_BYTES, &text);
    json_w_string(writer, core_buf_str(&text));
}

static void write_head_json(const laketickets_book *book, const laketickets_row *row, json_writer_t *writer) {
    json_w_key(writer, (core_str_t){"project", 7});
    json_w_string(writer, book->projects[row->project].name);
    json_w_key(writer, (core_str_t){"number", 6});
    json_w_u64(writer, row->number);
    json_w_key(writer, (core_str_t){"title", 5});
    json_w_string(writer, (core_str_t){row->title, row->title_length});
    json_w_key(writer, (core_str_t){"becomes", 7});
    json_w_string(writer, core_str_from_cstr(future_names[row->becomes]));
    json_w_key(writer, (core_str_t){"look", 4});
    json_w_begin_array(writer);
    for (uint32_t bit = 0; bit < LAKETICKETS_REASON_COUNT; bit++) {
        if ((row->look & (1u << bit)) != 0) json_w_string(writer, core_str_from_cstr(reason_names[bit]));
    }
    json_w_end_array(writer);
}

static void write_flags_json(const laketickets_book *book, const laketickets_row *row, json_writer_t *writer) {
    json_w_key(writer, (core_str_t){"origin", 6});
    json_w_string(writer, core_str_from_cstr(row->is_user ? "user" : "foreign"));
    json_w_key(writer, (core_str_t){"private", 7});
    json_w_bool(writer, book->projects[row->project].is_private);
    json_w_key(writer, (core_str_t){"main", 4});
    json_w_bool(writer, row->is_main);
    json_w_key(writer, (core_str_t){"parent", 6});
    if (row->has_parent) {
        write_ticket_json(book, &row->parent, writer);
    } else {
        json_w_null(writer);
    }
}

static void write_counts_json(const laketickets_row *row, json_writer_t *writer) {
    json_w_key(writer, (core_str_t){"boxes_open", 10});
    json_w_u64(writer, row->boxes_open);
    json_w_key(writer, (core_str_t){"boxes_ticked", 12});
    json_w_u64(writer, row->boxes_ticked);
    json_w_key(writer, (core_str_t){"goal", 4});
    json_w_bool(writer, row->has_goal);
    json_w_key(writer, (core_str_t){"done_when", 9});
    json_w_bool(writer, row->has_done);
}

bool laketickets_put_json(const laketickets_book *book, uint32_t row_index, core_buf_t *line) {
    const laketickets_row *row;
    json_writer_t writer;
    if (book == NULL || line == NULL || row_index >= book->row_count || !json_w_init(&writer, line)) return false;
    row = &book->rows[row_index];
    json_w_begin_object(&writer);
    write_head_json(book, row, &writer);
    write_flags_json(book, row, &writer);
    write_lists_json(book, row, &writer);
    write_counts_json(row, &writer);
    write_digest_json(row, &writer);
    json_w_end_object(&writer);
    core_buf_put_char(line, '\n');
    return json_w_done(&writer) && !core_buf_overflow(line);
}
