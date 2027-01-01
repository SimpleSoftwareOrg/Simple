#include "lib/view/rows/guide/rows_guide.h"

typedef struct guide_level {
    uint32_t shape;
    uint32_t next;
} guide_level;

typedef struct guide_pen {
    const rows_table *table;
    core_buf_t *out;
    guide_level levels[ROWS_LEVELS_MAX];
    uint32_t depth;
    uint8_t reserved[4];
} guide_pen;

static const char *const guide_kinds[] = {
    [ROWS_COLUMN_WORDS] = "words",
    [ROWS_COLUMN_IDENTITY] = "id",
    [ROWS_COLUMN_PICTURE] = "picture",
    [ROWS_COLUMN_SWITCH] = "true or false",
    [ROWS_COLUMN_NUMBER] = "whole number",
    [ROWS_COLUMN_MONEY] = "money in cents",
    [ROWS_COLUMN_DAY] = "day, 2026-12-31",
    [ROWS_COLUMN_MOMENT] = "local day and time, 2026-12-31T22:00",
    [ROWS_COLUMN_CLOCK] = "local time, 22:00",
    [ROWS_COLUMN_STATE] = "state",
    [ROWS_COLUMN_LINK] = "link for _go",
};

static void guide_put(guide_pen *pen, const char *text) {
    core_buf_put_str(pen->out, core_str_from_cstr(text));
}

static void guide_indent(guide_pen *pen) {
    for (uint32_t level = 0; level < pen->depth; level++) guide_put(pen, "  ");
}

static bool guide_words_only(const rows_field *column) {
    return column->fact == NULL && column->kind >= ROWS_COLUMN_NUMBER && column->kind <= ROWS_COLUMN_STATE;
}

static void guide_states(guide_pen *pen, const rows_field *column) {
    core_str_t left = core_str_from_cstr(column->states);
    core_str_t word = {0};
    for (const char *before = ", one of "; rows_state_next(&left, &word); before = ", ") {
        guide_put(pen, before);
        core_buf_put_str(pen->out, word);
    }
}

static void guide_with(guide_pen *pen, const rows_field *column) {
    core_str_t left = core_str_from_cstr(column->with);
    core_str_t name = {0};
    for (const char *before = " Only together with "; rows_state_next(&left, &name); before = " and ") {
        guide_put(pen, before);
        core_buf_put_str(pen->out, name);
    }
    guide_put(pen, ".");
}

static void guide_column(guide_pen *pen, const rows_field *column) {
    guide_indent(pen);
    guide_put(pen, column->name);
    guide_put(pen, " (");
    guide_put(pen, guide_words_only(column) ? "finished words" : guide_kinds[column->kind]);
    if (column->states != NULL) guide_states(pen, column);
    if (column->field != ROWS_FIELD_NONE) guide_put(pen, ", field");
    core_buf_put_char(pen->out, ')');
    const char *said = column->fact != NULL ? column->fact : column->label;
    if (said != NULL) {
        guide_put(pen, ": ");
        guide_put(pen, said);
    }
    if (column->with != NULL) {
        guide_put(pen, ".");
        guide_with(pen, column);
    }
    core_buf_put_char(pen->out, '\n');
}

static void guide_list(guide_pen *pen, const char *name, uint32_t shape) {
    guide_indent(pen);
    guide_put(pen, name);
    guide_put(pen, ", a list. Each row:\n");
    pen->levels[pen->depth] = (guide_level){.shape = shape};
    pen->depth++;
    for (uint32_t index = 0; index < pen->table->column_count; index++) {
        if (pen->table->columns[index].shape == shape) guide_column(pen, &pen->table->columns[index]);
    }
}

static bool guide_step(guide_pen *pen) {
    guide_level *level = &pen->levels[pen->depth - 1];
    while (level->next < pen->table->list_count && pen->table->lists[level->next].parent != level->shape) level->next++;
    if (level->next == pen->table->list_count) {
        pen->depth--;
        return true;
    }
    const rows_list *list = &pen->table->lists[level->next];
    level->next++;
    if (pen->depth == ROWS_LEVELS_MAX) return false;
    guide_list(pen, list->name, list->shape);
    return true;
}

bool rows_guide(const rows_table *table, core_buf_t *out) {
    guide_pen pen = {.table = table, .out = out};
    if (!rows_table_sound(table)) return false;
    guide_list(&pen, "rows", table->shape);
    while (pen.depth > 0) {
        if (!guide_step(&pen)) return false;
    }
    return !core_buf_overflow(out);
}
