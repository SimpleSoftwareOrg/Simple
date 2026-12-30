#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_POSITIONS = 32, KNOWHOW_COLUMNS_ROLE_BAR = 1, KNOWHOW_COLUMNS_ROLE_DOOR = 2 };

void knowhow_columns_put_positions(rows *builder, uint32_t positions, const char *between) {
    const char *gap = between != NULL ? between : "";
    if (builder == NULL) return;
    rows_literal(builder, gap);
    rows_literal(builder, "positions ");
    gap = "";
    for (uint32_t position = 1; position <= KNOWHOW_COLUMNS_POSITIONS; position++) {
        if ((positions & ((uint32_t)1u << (position - 1u))) == 0u) continue;
        rows_literal(builder, gap);
        rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, position);
        gap = ", ";
    }
}

void knowhow_columns_put_roles(rows *builder, uint8_t roles, const char *between) {
    uint8_t all = KNOWHOW_COLUMNS_ROLE_BAR | KNOWHOW_COLUMNS_ROLE_DOOR;
    if (builder == NULL) return;
    rows_literal(builder, between != NULL ? between : "");
    if ((roles & KNOWHOW_COLUMNS_ROLE_BAR) != 0u) rows_literal(builder, "bar");
    if ((roles & all) == all) rows_literal(builder, ", ");
    if ((roles & KNOWHOW_COLUMNS_ROLE_DOOR) != 0u) rows_literal(builder, "door");
    rows_literal(builder, " (roles are set with labour set_role)");
}

static void knowhow_columns_put_list_flags(rows *builder, const knowhow_columns_list_line *line) {
    if (line->stale != 0u) rows_literal(builder, " | stale");
    if (line->archived != 0u) rows_literal(builder, " | archived");
    if (line->required != 0u) rows_literal(builder, " | required reading");
    rows_literal(builder, "\n");
}

void knowhow_columns_put_list_line(rows *builder, const knowhow_columns_list_line *line) {
    if (builder == NULL || line == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, line->article);
    rows_literal(builder, " | ");
    if (line->title.len == 0u) rows_literal(builder, "(text not available)");
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, line->title, ROWS_MASK_SPACE);
    rows_literal(builder, " | category ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, line->category);
    rows_literal(builder, " | ");
    rows_literal(builder, line->owners_only != 0u ? "owners only" : "staff");
    rows_literal(builder, " | version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, line->version);
    rows_literal(builder, " | ");
    knowhow_columns_put_time(builder, KNOWHOW_COLUMNS_TEXT_KEY, line->changed_us);
    rows_literal(builder, " by ");
    knowhow_columns_put_name(builder, line->editor_name, line->editor);
    knowhow_columns_put_list_flags(builder, line);
}

void knowhow_columns_put_list_more(rows *builder, uint32_t next) {
    if (builder == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "More: ask again with offset ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, next);
    rows_literal(builder, ".\n");
}

void knowhow_columns_put_version_line_item(rows *builder, const knowhow_columns_version_line *line) {
    if (builder == NULL || line == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, line->version);
    rows_literal(builder, " | ");
    knowhow_columns_put_time(builder, KNOWHOW_COLUMNS_TEXT_KEY, line->time_us);
    rows_literal(builder, " | ");
    knowhow_columns_put_name(builder, line->editor_name, line->editor);
    rows_literal(builder, " | ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, line->total_bytes);
    rows_literal(builder, " bytes | text ");
    rows_text(builder, KNOWHOW_COLUMNS_TEXT_KEY, line->store_state);
    rows_literal(builder, line->restored != 0u ? " | restores an earlier version\n" : "\n");
}

void knowhow_columns_put_link_line(rows *builder, const knowhow_columns_link_item *link) {
    if (builder == NULL || link == NULL) return;
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, link->article);
    rows_literal(builder, " ");
    if (link->has_text != 0u) {
        rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, link->title, ROWS_MASK_SPACE);
    } else {
        rows_literal(builder, "(text not available)");
    }
    if (link->archived != 0u) rows_literal(builder, " (archived)");
}

void knowhow_columns_put_restored_line(rows *builder, uint32_t article, uint32_t from_version, uint32_t into_version) {
    if (builder == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "Restored article ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, article);
    rows_literal(builder, ": version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, from_version);
    rows_literal(builder, " is now version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, into_version);
    rows_literal(builder, ": ");
}
