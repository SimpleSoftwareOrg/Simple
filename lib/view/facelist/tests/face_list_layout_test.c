#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_list.h"

enum {
    LAYOUT_BUF = 16384,
    LAYOUT_SHAPE = 1,
    LAYOUT_START = 200,
    LAYOUT_WIDE = 600,
    LAYOUT_END = 1500,
    LAYOUT_COLS_MAX = 6,
    LAYOUT_ARROW_FLOOR = 24
};

typedef struct layout_case {
    const rows_table *table;
    const char *opens;
    uint32_t room;
    uint32_t reserved;
} layout_case;

typedef struct layout_weights {
    uint32_t col[LAYOUT_COLS_MAX];
    uint32_t count;
    uint32_t arrow;
} layout_weights;

static const rows_field layout_two_fields[] = {
    {.name = "id", .shape = LAYOUT_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "subject", .shape = LAYOUT_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "status", .shape = LAYOUT_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "open", .shape = LAYOUT_SHAPE, .key = 4, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table layout_two_table = {.columns = layout_two_fields, .shape = LAYOUT_SHAPE, .column_count = 4};

static const rows_field layout_four_fields[] = {
    {.name = "id", .shape = LAYOUT_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "title", .shape = LAYOUT_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
    {.name = "state", .shape = LAYOUT_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "when", .shape = LAYOUT_SHAPE, .key = 4, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "When"},
    {.name = "fee", .shape = LAYOUT_SHAPE, .key = 5, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Fee"},
    {.name = "open", .shape = LAYOUT_SHAPE, .key = 6, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table layout_four_table = {.columns = layout_four_fields, .shape = LAYOUT_SHAPE, .column_count = 6};

static const rows_field layout_mixed_fields[] = {
    {.name = "id", .shape = LAYOUT_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "name", .shape = LAYOUT_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "status", .shape = LAYOUT_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
    {.name = "count", .shape = LAYOUT_SHAPE, .key = 4, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Count"},
    {.name = "opens_at", .shape = LAYOUT_SHAPE, .key = 5, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Opens"},
    {.name = "day", .shape = LAYOUT_SHAPE, .key = 6, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "updated", .shape = LAYOUT_SHAPE, .key = 7, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Updated"},
    {.name = "open", .shape = LAYOUT_SHAPE, .key = 8, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table layout_mixed_table = {.columns = layout_mixed_fields, .shape = LAYOUT_SHAPE, .column_count = 8};

static const rows_field layout_widest_fields[] = {
    {.name = "id", .shape = LAYOUT_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "first", .shape = LAYOUT_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "First"},
    {.name = "second", .shape = LAYOUT_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Second"},
    {.name = "third", .shape = LAYOUT_SHAPE, .key = 4, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Third"},
    {.name = "fourth", .shape = LAYOUT_SHAPE, .key = 5, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Fourth"},
    {.name = "fifth", .shape = LAYOUT_SHAPE, .key = 6, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Fifth"},
    {.name = "sixth", .shape = LAYOUT_SHAPE, .key = 7, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Sixth"},
    {.name = "open", .shape = LAYOUT_SHAPE, .key = 8, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table layout_widest_table = {.columns = layout_widest_fields, .shape = LAYOUT_SHAPE, .column_count = 8};

static const rows_field layout_small_fields[] = {
    {.name = "id", .shape = LAYOUT_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "count", .shape = LAYOUT_SHAPE, .key = 2, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Count"},
    {.name = "opens_at", .shape = LAYOUT_SHAPE, .key = 3, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Opens"},
    {.name = "open", .shape = LAYOUT_SHAPE, .key = 4, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table layout_small_table = {.columns = layout_small_fields, .shape = LAYOUT_SHAPE, .column_count = 4};

static const rows_table *const layout_tables[] = {
    &layout_two_table,
    &layout_four_table,
    &layout_mixed_table,
    &layout_widest_table,
    &layout_small_table,
};

static char layout_doc[LAYOUT_BUF];
static char layout_prev[LAYOUT_BUF];

static face_list_ask layout_make_ask(const rows_table *table, const char *opens, uint32_t room) {
    return (face_list_ask){
        .table = table,
        .name = core_str_from_cstr("items"),
        .read = core_str_from_cstr("desk.items"),
        .title = core_str_from_cstr("Items"),
        .icon = core_str_from_cstr("info"),
        .opens = opens,
        .room = room,
        .rows = 10,
    };
}

static uint32_t layout_least_literal(uint8_t kind) {
    if (kind == ROWS_COLUMN_WORDS) return 160;
    if (kind == ROWS_COLUMN_MOMENT) return 144;
    if (kind == ROWS_COLUMN_STATE) return 120;
    if (kind == ROWS_COLUMN_DAY || kind == ROWS_COLUMN_MONEY) return 96;
    if (kind == ROWS_COLUMN_NUMBER) return 64;
    if (kind == ROWS_COLUMN_CLOCK) return 56;
    return 0;
}

static const char *layout_part_end(const char *start) {
    uint32_t depth = 0;
    for (const char *cursor = start; *cursor != '\0'; cursor++) {
        if (*cursor == '{') depth++;
        if (*cursor == '}') {
            depth--;
            if (depth == 0) return cursor;
        }
    }
    return NULL;
}

static uint32_t layout_find_weight(const char *doc, const char *part_id) {
    char needle[24];
    size_t part_len = strlen(part_id);
    memcpy(needle, "{\"id\":\"", 7);
    memcpy(needle + 7, part_id, part_len);
    memcpy(needle + 7 + part_len, "\",", 3);
    const char *found = strstr(doc, needle);
    if (found == NULL) return 0;
    const char *end = layout_part_end(found);
    const char *mark = strstr(found, "\"weight\":");
    if (mark == NULL || end == NULL || mark > end) return 0;
    return (uint32_t)(mark[9] - '0');
}

static layout_weights layout_read_weights(const char *doc, const char *prefix, const char *go_id) {
    layout_weights out = {0};
    char part_id[4];
    part_id[0] = prefix[0];
    part_id[2] = '\0';
    for (uint32_t index = 0; index < LAYOUT_COLS_MAX; index++) {
        part_id[1] = (char)('0' + index);
        uint32_t weight = layout_find_weight(doc, part_id);
        if (weight == 0) break;
        out.col[out.count] = weight;
        out.count++;
    }
    out.arrow = layout_find_weight(doc, go_id);
    return out;
}

static uint32_t layout_weight_sum(const layout_weights *weights) {
    uint32_t sum = weights->arrow;
    for (uint32_t index = 0; index < weights->count; index++) sum += weights->col[index];
    return sum;
}

static uint32_t layout_available(uint32_t room, bool inset, const layout_weights *weights) {
    uint32_t children = weights->count + (weights->arrow > 0 ? 1U : 0U);
    uint32_t gaps = children > 1U ? (children - 1U) * 8U : 0U;
    uint32_t inner = room - 24U - 16U - (inset ? 32U : 0U);
    return inner - gaps;
}

static void layout_compute_widths(uint32_t room, bool inset, const layout_weights *weights, uint32_t widths[LAYOUT_COLS_MAX]) {
    uint32_t avail = layout_available(room, inset, weights);
    uint32_t total = layout_weight_sum(weights);
    for (uint32_t index = 0; index < weights->count; index++) {
        widths[index] = (avail * weights->col[index]) / total;
    }
    if (weights->arrow > 0 && weights->count > 0) {
        uint32_t arrow_px = (avail * weights->arrow) / total;
        if (arrow_px < LAYOUT_ARROW_FLOOR) {
            uint32_t miss = LAYOUT_ARROW_FLOOR - arrow_px;
            widths[weights->count - 1U] = widths[weights->count - 1U] > miss ? widths[weights->count - 1U] - miss : 0U;
        }
    }
}

static uint32_t layout_table_least(const rows_table *table, uint32_t target) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < table->column_count; index++) {
        uint32_t least = layout_least_literal(table->columns[index].kind);
        if (least == 0) continue;
        if (seen == target) return least;
        seen++;
    }
    return 0;
}

static void layout_check_real_case(ctest_t *test, const layout_case *item) {
    core_buf_t out;
    face_list_ask ask = layout_make_ask(item->table, item->opens, item->room);
    CHECK(test, core_buf_init(&out, layout_doc, sizeof layout_doc));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    layout_weights weights = layout_read_weights(core_buf_cstr(&out), "c", "row_go");
    CHECK(test, weights.count >= 1);
    CHECK_EQ_U64(test, weights.arrow, item->opens != NULL ? 2 : 0);
    uint32_t widths[LAYOUT_COLS_MAX] = {0};
    layout_compute_widths(item->room, item->opens != NULL, &weights, widths);
    for (uint32_t index = 0; weights.count > 1 && index < weights.count; index++) {
        CHECK(test, widths[index] >= layout_table_least(item->table, index));
    }
}

static void t_face_list_real_widths(ctest_t *test) {
    static const uint32_t rooms[] = {600, 768, 980, 1280};
    for (uint32_t tbl = 0; tbl < 5; tbl++) {
        for (uint32_t pos = 0; pos < 4; pos++) {
            layout_case closed = {.table = layout_tables[tbl], .opens = NULL, .room = rooms[pos]};
            layout_case opened = {.table = layout_tables[tbl], .opens = "open", .room = rooms[pos]};
            layout_check_real_case(test, &closed);
            layout_check_real_case(test, &opened);
        }
    }
}

static void layout_check_label_offsets(ctest_t *test, const layout_weights *head_w, const uint32_t *head_px, const uint32_t *cell_px) {
    uint32_t head_pos = 0;
    uint32_t cell_pos = 16;
    for (uint32_t index = 0; index < head_w->count; index++) {
        uint32_t diff = head_pos > cell_pos ? head_pos - cell_pos : cell_pos - head_pos;
        CHECK(test, diff <= 16);
        head_pos += head_px[index] + 8U;
        cell_pos += cell_px[index] + 8U;
    }
}

static void layout_check_labels_at_room(ctest_t *test, const rows_table *table, uint32_t room) {
    core_buf_t out;
    face_list_ask ask = layout_make_ask(table, "open", room);
    CHECK(test, core_buf_init(&out, layout_doc, sizeof layout_doc));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    layout_weights head_w = layout_read_weights(core_buf_cstr(&out), "h", "h_go");
    layout_weights cell_w = layout_read_weights(core_buf_cstr(&out), "c", "row_go");
    CHECK_EQ_U64(test, head_w.count, cell_w.count);
    uint32_t head_px[LAYOUT_COLS_MAX] = {0};
    uint32_t cell_px[LAYOUT_COLS_MAX] = {0};
    layout_compute_widths(room, false, &head_w, head_px);
    layout_compute_widths(room, true, &cell_w, cell_px);
    layout_check_label_offsets(test, &head_w, head_px, cell_px);
}

static void t_face_list_labels_over_columns(ctest_t *test) {
    for (uint32_t tbl = 0; tbl < 5; tbl++) {
        for (uint32_t room = LAYOUT_WIDE; room <= LAYOUT_END; room++) {
            layout_check_labels_at_room(test, layout_tables[tbl], room);
        }
    }
}

static void layout_write_room(ctest_t *test, uint32_t room, char *target) {
    core_buf_t out;
    face_list_ask ask = layout_make_ask(&layout_widest_table, "open", room);
    CHECK(test, core_buf_init(&out, target, LAYOUT_BUF));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
}

static void t_face_list_steps(ctest_t *test) {
    layout_write_room(test, LAYOUT_START, layout_prev);
    for (uint32_t room = LAYOUT_START + 1U; room < LAYOUT_WIDE; room++) {
        layout_write_room(test, room, layout_doc);
        CHECK_EQ_STR(test, layout_doc, layout_prev);
    }
    layout_write_room(test, LAYOUT_WIDE, layout_doc);
    CHECK(test, strcmp(layout_doc, layout_prev) != 0);
    memcpy(layout_prev, layout_doc, LAYOUT_BUF);
    for (uint32_t room = LAYOUT_WIDE + 1U; room <= LAYOUT_END; room++) {
        layout_write_room(test, room, layout_doc);
        bool edge = room == 768U || room == 960U || room == 1200U;
        CHECK(test, (strcmp(layout_doc, layout_prev) != 0) == edge);
        memcpy(layout_prev, layout_doc, LAYOUT_BUF);
    }
}

CTEST_SUITE("face_list_layout",
            {"real_widths", t_face_list_real_widths},
            {"labels_over_columns", t_face_list_labels_over_columns},
            {"steps", t_face_list_steps})
