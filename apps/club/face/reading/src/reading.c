#include "apps/club/face/reading/reading.h"

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    READING_COLUMNS = 6,
    READING_LISTS = 1,
    READING_ROWS_MAX = 40,
    READING_HEADLINE_ROOM = 40
};

enum { READING_SHAPE_READING = 1, READING_SHAPE_ROW = 2 };

enum {
    READING_KEY_ID = 1,
    READING_KEY_HEADLINE = 2,
    READING_KEY_OPEN = 3,
    READING_KEY_TITLE = 4,
    READING_KEY_LINE_WORDS = 5
};

static const rows_field reading_columns[READING_COLUMNS] = {
    {.name = "id", .shape = READING_SHAPE_READING, .key = READING_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "headline", .shape = READING_SHAPE_READING, .key = READING_KEY_HEADLINE, .kind = ROWS_COLUMN_WORDS,
     .label = "Summary", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = READING_SHAPE_ROW, .key = READING_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "open", .shape = READING_SHAPE_ROW, .key = READING_KEY_OPEN, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "article"},
    {.name = "title", .shape = READING_SHAPE_ROW, .key = READING_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Article", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "line_words", .shape = READING_SHAPE_ROW, .key = READING_KEY_LINE_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Details", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list reading_lists[READING_LISTS] = {
    {.name = "rows", .shape = READING_SHAPE_ROW, .parent = READING_SHAPE_READING},
};

const rows_table reading_table = {
    .columns = reading_columns,
    .lists = reading_lists,
    .shape = READING_SHAPE_READING,
    .column_count = READING_COLUMNS,
    .list_count = READING_LISTS,
};

typedef struct reading_count_info {
    uint32_t shown;
    bool has_more;
    uint8_t reserved[3];
} reading_count_info;

static bool reading_row_has_id(const rows_data *unread, rows_place row) {
    char digits[ROWS_DIGITS_BYTES];
    return rows_data_text(unread, row, core_str_from_cstr("id"), digits).len > 0u;
}

static reading_count_info reading_count_rows(const rows_data *unread) {
    reading_count_info info = {0};
    rows_place row = {0};
    uint64_t rest = rows_data_rest(unread, (rows_place){.end = unread->bytes}, unread->table->shape);
    info.has_more = rest > 0u;
    while (rows_data_next(unread, &row)) {
        if (!reading_row_has_id(unread, row)) continue;
        if (info.shown >= READING_ROWS_MAX) {
            info.has_more = true;
            break;
        }
        info.shown++;
    }
    return info;
}

static void reading_put_headline(rows *builder, reading_count_info info) {
    char text[READING_HEADLINE_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, text, sizeof text)) return;
    if (info.has_more) core_buf_put_str(&buffer, core_str_from_cstr("More than "));
    core_buf_put_u64(&buffer, info.shown);
    core_buf_put_str(&buffer, core_str_from_cstr(" to read"));
    rows_text(builder, READING_KEY_HEADLINE, core_buf_str(&buffer));
}

static void reading_copy_cell(rows *builder, core_str_t text, uint8_t key) {
    if (text.len > 0u) rows_text_data(builder, key, text);
}

static void reading_emit_row(rows *builder, const rows_data *unread, rows_place row) {
    static const struct {
        const char *name;
        uint8_t key;
        uint8_t reserved[7];
    } cells[] = {{.name = "id", .key = READING_KEY_ID},
                 {.name = "open", .key = READING_KEY_OPEN},
                 {.name = "title", .key = READING_KEY_TITLE},
                 {.name = "line_words", .key = READING_KEY_LINE_WORDS}};
    char digits[ROWS_DIGITS_BYTES];
    rows_begin(builder, READING_SHAPE_ROW);
    for (size_t index = 0; index < sizeof cells / sizeof cells[0]; index++) {
        reading_copy_cell(builder, rows_data_text(unread, row, core_str_from_cstr(cells[index].name), digits), cells[index].key);
    }
}

void reading_fill(rows *builder, const rows_data *unread, bool cut) {
    reading_count_info info;
    rows_place row = {0};
    uint32_t emitted = 0;
    if (builder == NULL || unread == NULL || unread->table == NULL) return;
    info = reading_count_rows(unread);
    if (info.shown == 0u) return;
    info.has_more = info.has_more || cut;
    rows_begin(builder, READING_SHAPE_READING);
    rows_text(builder, READING_KEY_ID, core_str_from_cstr("reading"));
    reading_put_headline(builder, info);
    while (emitted < info.shown && rows_data_next(unread, &row)) {
        if (!reading_row_has_id(unread, row)) continue;
        reading_emit_row(builder, unread, row);
        emitted++;
    }
}
