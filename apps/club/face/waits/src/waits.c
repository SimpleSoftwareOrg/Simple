#include "apps/club/face/waits/waits.h"

#include "lib/base/core/buf.h"

enum {
    WAITS_COLUMNS = 8,
    WAITS_LISTS = 2,
    WAITS_KEY_ID = 1,
    WAITS_KEY_TEXT = 2,
    WAITS_KEY_TO = 3,
    WAITS_KEY_TITLE = 4,
    WAITS_COUNT_MAX = 40,
    WAITS_TEXT_BYTES = 64,
    WAITS_SOURCES_MAX = 2
};

typedef struct waits_card_source {
    const rows_data *data;
    const char *row_id;
    const char *one;
    const char *many;
    const char *link;
    uint16_t shape;
    bool read;
    bool cut;
    bool from_text;
    uint8_t reserved[3];
} waits_card_source;

typedef struct waits_card_tally {
    uint32_t count;
    bool more;
    uint8_t reserved[3];
} waits_card_tally;

static const rows_field waits_card_columns[WAITS_COLUMNS] = {
    {.name = "id", .shape = WAITS_SHAPE_OUTER, .key = WAITS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = WAITS_SHAPE_OUTER, .key = WAITS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Waits", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = WAITS_SHAPE_ROW, .key = WAITS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = WAITS_SHAPE_ROW, .key = WAITS_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Waiting", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = WAITS_SHAPE_ROW, .key = WAITS_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "page_knowhow"},
    {.name = "id", .shape = WAITS_SHAPE_POST, .key = WAITS_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = WAITS_SHAPE_POST, .key = WAITS_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Waiting", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = WAITS_SHAPE_POST, .key = WAITS_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "page_posts"},
};

static const rows_list waits_card_lists[WAITS_LISTS] = {
    {.name = "posts", .shape = WAITS_SHAPE_POST, .parent = WAITS_SHAPE_OUTER},
    {.name = "rows", .shape = WAITS_SHAPE_ROW, .parent = WAITS_SHAPE_OUTER},
};

const rows_table waits_table = {
    .columns = waits_card_columns,
    .lists = waits_card_lists,
    .shape = WAITS_SHAPE_OUTER,
    .column_count = WAITS_COLUMNS,
    .list_count = WAITS_LISTS,
};

static core_str_t waits_card_text_row(const waits_card_source *source, char digits[ROWS_DIGITS_BYTES]) {
    rows_place place = {0};
    if (!source->read || source->data == NULL || source->data->table == NULL) return (core_str_t){0};
    if (!rows_data_next(source->data, &place)) return (core_str_t){0};
    return rows_data_text(source->data, place, core_str_from_cstr("text"), digits);
}

static waits_card_tally waits_card_tally_rows(const waits_card_source *source) {
    waits_card_tally tally = {.more = source->cut};
    rows_place place = {0};
    while (tally.count < WAITS_COUNT_MAX && rows_data_next(source->data, &place)) {
        tally.count += 1u;
    }
    if (tally.count == WAITS_COUNT_MAX && rows_data_next(source->data, &place)) tally.more = true;
    if (rows_data_rest(source->data, (rows_place){.end = source->data->bytes}, source->data->table->shape) > 0u) {
        tally.more = true;
    }
    return tally;
}

static waits_card_tally waits_card_tally_source(const waits_card_source *source) {
    char digits[ROWS_DIGITS_BYTES];
    if (!source->read || source->data == NULL || source->data->table == NULL) return (waits_card_tally){0};
    if (source->from_text) {
        return (waits_card_tally){.count = waits_card_text_row(source, digits).len > 0u ? 1u : 0u};
    }
    return waits_card_tally_rows(source);
}

static core_str_t waits_card_words(const waits_card_source *source, waits_card_tally tally,
                                   char room[WAITS_TEXT_BYTES]) {
    core_buf_t out;
    if (!core_buf_init(&out, room, WAITS_TEXT_BYTES)) return (core_str_t){0};
    if (tally.more) {
        core_buf_put_str(&out, core_str_from_cstr("More than "));
        core_buf_put_u64(&out, tally.count);
        core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, core_str_from_cstr(source->many));
    } else if (tally.count == 1u) {
        core_buf_put_str(&out, core_str_from_cstr("1 "));
        core_buf_put_str(&out, core_str_from_cstr(source->one));
    } else {
        core_buf_put_u64(&out, tally.count);
        core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, core_str_from_cstr(source->many));
    }
    return core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static void waits_card_emit_post(rows *builder, const waits_card_source *source) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = waits_card_text_row(source, digits);
    if (text.len == 0u) return;
    rows_begin(builder, source->shape);
    rows_text_data(builder, WAITS_KEY_ID, core_str_from_cstr(source->row_id));
    rows_text_data(builder, WAITS_KEY_TEXT, text);
    rows_text_data(builder, WAITS_KEY_TO, core_str_from_cstr(source->link));
}

static void waits_card_emit_row(rows *builder, const waits_card_source *source, waits_card_tally tally) {
    char room[WAITS_TEXT_BYTES];
    core_str_t text;
    if (source->from_text) {
        waits_card_emit_post(builder, source);
        return;
    }
    text = waits_card_words(source, tally, room);
    if (text.len == 0u) return;
    rows_begin(builder, source->shape);
    rows_text_data(builder, WAITS_KEY_ID, core_str_from_cstr(source->row_id));
    rows_text_data(builder, WAITS_KEY_TEXT, text);
    rows_text_data(builder, WAITS_KEY_TO, core_str_from_cstr(source->link));
}

static void waits_card_emit_all(rows *builder, const waits_card_source *sources, uint32_t count) {
    waits_card_tally tallies[WAITS_SOURCES_MAX];
    bool any = false;
    if (count > WAITS_SOURCES_MAX) return;
    for (uint32_t index = 0u; index < count; index++) {
        tallies[index] = waits_card_tally_source(&sources[index]);
        any = any || tallies[index].count > 0u;
    }
    if (!any) return;
    rows_begin(builder, WAITS_SHAPE_OUTER);
    rows_text_data(builder, WAITS_KEY_ID, core_str_from_cstr("waits"));
    for (uint32_t index = 0u; index < count; index++) {
        if (tallies[index].count == 0u) continue;
        waits_card_emit_row(builder, &sources[index], tallies[index]);
    }
}

static waits_card_source waits_card_posts_source(const waits_ask *ask) {
    return (waits_card_source){.data = ask->posts, .row_id = "posts", .link = "page_posts:all",
                               .shape = WAITS_SHAPE_POST, .read = ask->posts_read, .cut = ask->posts_cut,
                               .from_text = true};
}

static waits_card_source waits_card_articles_source(const waits_ask *ask) {
    return (waits_card_source){.data = ask->articles, .row_id = "articles", .one = "article to read",
                               .many = "articles to read", .link = "page_knowhow:all",
                               .shape = WAITS_SHAPE_ROW, .read = ask->articles_read, .cut = ask->articles_cut};
}

void waits_fill(rows *builder, const waits_ask *ask) {
    waits_card_source sources[WAITS_SOURCES_MAX];
    if (builder == NULL || ask == NULL) return;
    sources[0] = waits_card_posts_source(ask);
    sources[1] = waits_card_articles_source(ask);
    waits_card_emit_all(builder, sources, WAITS_SOURCES_MAX);
}
