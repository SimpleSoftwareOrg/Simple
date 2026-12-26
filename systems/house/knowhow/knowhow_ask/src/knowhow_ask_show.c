#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static void put_head(rows *builder, const knowhow_ask_shown *shown) {
    knowhow_columns_head head = {
        .title = shown->parts.parts[KNOWHOW_PART_TITLE],
        .editor_name = house_roles_name(shown->facts->roles, shown->version->editor),
        .time_us = shown->version->time_us,
        .article = shown->article->article,
        .version = shown->version->number,
        .latest = shown->article->latest,
        .editor = shown->version->editor,
        .category = shown->article->category,
        .owners_only = shown->article->access == KNOWHOW_ACCESS_OWNERS ? 1u : 0u,
        .restored = (shown->version->flags & KNOWHOW_FLAG_RESTORED) != 0u ? 1u : 0u,
    };
    knowhow_columns_put_head_line(builder, &head);
}

static void put_body(rows *builder, const knowhow_ask_shown *shown, uint32_t offset) {
    knowhow_columns_body_page page = {
        .body = shown->parts.parts[KNOWHOW_PART_BODY],
        .article = shown->article->article,
        .version = shown->version->number,
        .offset = offset,
        .room = KNOWHOW_ASK_PAGE_BYTES - KNOWHOW_ASK_PAGE_SLACK,
    };
    knowhow_columns_put_body_page(builder, &page);
}

static void put_from_piece(rows *builder, const knowhow_ask_shown *shown) {
    knowhow_columns_steps_at at_step = {
        .steps = shown->parts.parts[KNOWHOW_PART_STEPS],
        .start = shown->target.start,
        .number = shown->target.number,
        .continued = shown->target.continued,
    };
    if (shown->target.is_step != 0u) {
        knowhow_columns_put_steps_from(builder, &at_step);
        put_body(builder, shown, 0);
        return;
    }
    put_body(builder, shown, shown->target.start);
}

void knowhow_ask_fill_article(rows *builder, const void *subject) {
    const knowhow_ask_shown *shown = subject;
    put_head(builder, shown);
    if (shown->piece > 0u) {
        put_from_piece(builder, shown);
        return;
    }
    if (shown->offset == 0u) {
        knowhow_ask_put_about(builder, shown);
        knowhow_columns_put_tags_line(builder, shown->parts.parts[KNOWHOW_PART_TAGS]);
        knowhow_columns_put_steps(builder, shown->parts.parts[KNOWHOW_PART_STEPS]);
    }
    put_body(builder, shown, shown->offset);
}
