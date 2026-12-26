#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/tickets/laketickets_sides.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

enum { SIDES_SHORT_HEX = 6 };

static const char *const field_names[] = {"ticket", "state", "title", "words", "parent", "order", "boxes"};
static const char *const why_names[] = {
    "only here", "only there", "changed here", "changed there", "changed on both sides", "not readable here",
};
static const char hex_digits[] = "0123456789abcdef";

static void put_clean(core_str_t text, core_buf_t *out) {
    laketickets_row row = {0};
    laketickets_clean_title(&row, text);
    core_buf_put(out, row.title, row.title_length);
}

static void put_short_hex(const uint8_t digest[LAKETICKETS_DIGEST_BYTES], core_buf_t *out) {
    for (uint32_t index = 0; index < SIDES_SHORT_HEX; index++) {
        core_buf_put_char(out, hex_digits[(digest[index] >> 4) & 15u]);
        core_buf_put_char(out, hex_digits[digest[index] & 15u]);
    }
}

static void put_order(const laketickets_face *face, core_buf_t *out) {
    if (face->wait_count == 0) {
        core_buf_put_str(out, (core_str_t){"none", 4});
        return;
    }
    for (uint32_t index = 0; index < face->wait_count; index++) {
        if (index > 0) core_buf_put_str(out, (core_str_t){", ", 2});
        put_clean(face->waits[index], out);
    }
}

static void put_boxes(const laketickets_face *face, core_buf_t *out) {
    core_buf_put_u64(out, face->boxes_ticked);
    core_buf_put_str(out, (core_str_t){" of ", 4});
    core_buf_put_u64(out, (uint64_t)face->boxes_ticked + face->boxes_open);
    core_buf_put_str(out, (core_str_t){" ticked", 7});
}

static void put_value(const laketickets_face *face, laketickets_field field, core_buf_t *out) {
    if (face == NULL || field == LAKETICKETS_FIELD_TICKET) return;
    if (field == LAKETICKETS_FIELD_STATE) {
        core_buf_put_str(out, core_str_from_cstr(face->is_closed ? "closed" : "open"));
    } else if (field == LAKETICKETS_FIELD_TITLE) {
        put_clean(face->title, out);
    } else if (field == LAKETICKETS_FIELD_WORDS) {
        put_short_hex(face->digest, out);
    } else if (field == LAKETICKETS_FIELD_PARENT) {
        if (face->parent.len == 0) {
            core_buf_put_str(out, (core_str_t){"none", 4});
        } else {
            put_clean(face->parent, out);
        }
    } else if (field == LAKETICKETS_FIELD_ORDER) {
        put_order(face, out);
    } else {
        put_boxes(face, out);
    }
}

static void put_difference_name(const laketickets_book *book, const laketickets_difference *difference, core_buf_t *line) {
    core_buf_put_str(line, book->projects[difference->project].name);
    if (difference->number == 0 && difference->item != 0) {
        core_buf_put_str(line, (core_str_t){" item ", 6});
        core_buf_put_u64(line, difference->item);
    } else {
        core_buf_put_char(line, '#');
        core_buf_put_u64(line, difference->number);
    }
}

bool laketickets_put_difference(const laketickets_book *book, const laketickets_difference *difference, core_buf_t *line) {
    if (book == NULL || difference == NULL || line == NULL || difference->project >= book->project_count) return false;
    put_difference_name(book, difference, line);
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(field_names[difference->field]));
    core_buf_put_char(line, '\t');
    core_buf_put_str(line, core_str_from_cstr(why_names[difference->why]));
    core_buf_put_char(line, '\t');
    put_value(difference->here, difference->field, line);
    core_buf_put_char(line, '\t');
    put_value(difference->there, difference->field, line);
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line);
}

bool laketickets_put_day(const laketickets_sides *sides, core_buf_t *line) {
    char date[EUTIME_DAY_TEXT_BYTES];
    uint64_t day_number;
    if (sides == NULL || sides->book == NULL || line == NULL || sides->code != LAKETICKETS_SIDES_FINE) return false;
    day_number = sides->now / LAKETICKETS_SIDES_DAY_SECONDS;
    if (day_number > LAKETICKETS_SIDES_LAST_DAY) return false;
    if (eutime_day_to_text((int32_t)day_number, date, sizeof date) != EUTIME_DAY_TEXT_BYTES) return false;
    core_buf_put(line, date, EUTIME_DAY_TEXT_BYTES);
    for (uint32_t index = 0; index < sides->book->project_count; index++) {
        core_buf_put_char(line, '\t');
        core_buf_put_str(line, sides->book->projects[index].name);
        core_buf_put_char(line, '\t');
        core_buf_put_u64(line, sides->compared[index]);
        core_buf_put_char(line, '\t');
        core_buf_put_u64(line, sides->differences[index]);
    }
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line);
}

void laketickets_put_sides_fault(laketickets_sides_code code, uint64_t number, core_buf_t *line) {
    if (line == NULL || code == LAKETICKETS_SIDES_FINE) return;
    core_buf_put_str(line, (core_str_t){"sides: ", 7});
    if (code == LAKETICKETS_SIDES_MISSING) {
        core_buf_put_str(line, core_str_from_cstr("a project is missing in the head\n"));
    } else if (code == LAKETICKETS_SIDES_OLD) {
        core_buf_put_str(line, core_str_from_cstr("the list is older than 26 hours\n"));
    } else if (code == LAKETICKETS_SIDES_AHEAD) {
        core_buf_put_str(line, core_str_from_cstr("the list was made after now\n"));
    } else if (code == LAKETICKETS_SIDES_CUT) {
        core_buf_put_str(line, core_str_from_cstr("the list was cut off\n"));
    } else if (code == LAKETICKETS_SIDES_STOPPED) {
        core_buf_put_str(line, core_str_from_cstr("the output cannot be written\n"));
    } else {
        core_buf_put_str(line, (core_str_t){"line ", 5});
        core_buf_put_u64(line, number);
        core_buf_put_str(line, core_str_from_cstr(" is not valid or not in order\n"));
    }
}
