#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static void put_archived(rows *builder, const knowhow_keep_article *article) {
    if (article->marks.archived == 0u) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Archived: list and search leave it out.\n");
}

static void put_checked(rows *builder, const knowhow_ask_shown *shown) {
    const knowhow_keep_marks *marks = &shown->article->marks;
    knowhow_columns_checked checked = {
        .checker_name = house_roles_name(shown->facts->roles, marks->checker),
        .created_us = shown->article->created_us,
        .checker = marks->checker,
        .checked_version = marks->checked_version,
        .checked_day = marks->checked_day,
        .today = shown->today,
    };
    knowhow_columns_put_checked(builder, &checked);
}

static void put_required(rows *builder, const knowhow_ask_shown *shown) {
    if (!knowhow_keep_required(shown->article)) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Required reading for ");
    knowhow_ask_put_required(builder, shown->facts->roles, &shown->article->marks);
    rows_literal(builder, ".\n");
}

bool knowhow_ask_asked_of(const knowhow_keep_article *article, uint32_t person) {
    const knowhow_keep_marks *marks = &article->marks;
    return marks->everyone != 0u || marks->roles != 0u || marks->positions != 0u || knowhow_keep_named(article, person);
}

static void put_own_read(rows *builder, const knowhow_ask_shown *shown) {
    const knowhow_keep_article *article = shown->article;
    bool read = knowhow_keep_has_read(shown->facts->receipts, article->article, article->latest, shown->caller.person);
    knowhow_columns_put_own_read(builder, read, knowhow_ask_asked_of(article, shown->caller.person), article->latest);
}

static void put_readers(rows *builder, const knowhow_ask_shown *shown) {
    const knowhow_receipts *receipts = shown->facts->receipts;
    const knowhow_receipt *receipt = knowhow_keep_receipt(receipts, shown->article->article);
    uint32_t count = receipts->reader_count < KNOWHOW_KEEP_READERS ? receipts->reader_count : KNOWHOW_KEEP_READERS;
    const char *between = ": ";
    if (shown->caller.role != HOUSE_ROLE_OWNER || receipt == NULL || receipt->readers == 0u) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Marked read for version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, receipt->version);
    for (uint32_t place = 0; place < count; place++) {
        if ((receipt->readers & ((uint64_t)1u << place)) == 0u) continue;
        rows_literal(builder, between);
        knowhow_ask_put_name(builder, shown->facts->roles, receipts->readers[place]);
        between = ", ";
    }
    rows_literal(builder, "\n");
}

static bool link_shown(const knowhow_ask_shown *shown, const knowhow_keep_article *target) {
    house_article_facts facts = {.access = target->access};
    house_knowhow_ask ask = {.article = &facts, .action = HOUSE_KNOWHOW_GET};
    return house_access_knowhow(&shown->caller, &ask).answer == HOUSE_ALLOWED;
}

static void fill_link_item(const knowhow_ask_shown *shown, const knowhow_keep_article *target,
                           knowhow_columns_link_item *item, knowhow_keep_parts *parts) {
    *item = (knowhow_columns_link_item){0};
    item->article = target->article;
    item->archived = target->marks.archived != 0u ? 1u : 0u;
    if (knowhow_keep_text_of(shown->facts->text, target->article, knowhow_keep_latest(target), parts)) {
        item->has_text = 1u;
        item->title = parts->parts[KNOWHOW_PART_TITLE];
    }
}

static void put_link(rows *builder, const knowhow_ask_shown *shown, const knowhow_keep_article *target) {
    knowhow_keep_parts parts;
    knowhow_columns_link_item item;
    fill_link_item(shown, target, &item, &parts);
    knowhow_columns_put_link_line(builder, &item);
}

static void put_links(rows *builder, const knowhow_ask_shown *shown) {
    const knowhow_keep_article *article = shown->article;
    uint32_t count = knowhow_keep_links(article);
    bool first = true;
    for (uint32_t place = 0; place < count; place++) {
        const knowhow_keep_article *target = knowhow_keep_find(shown->facts->book, article->marks.links[place]);
        if (target == NULL || !link_shown(shown, target)) continue;
        if (first) rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
        rows_literal(builder, first ? "See also: " : "; ");
        put_link(builder, shown, target);
        first = false;
    }
    if (!first) rows_literal(builder, "\n");
}

void knowhow_ask_put_about(rows *builder, const knowhow_ask_shown *shown) {
    put_archived(builder, shown->article);
    put_checked(builder, shown);
    put_required(builder, shown);
    put_own_read(builder, shown);
    put_readers(builder, shown);
    put_links(builder, shown);
}

static bool add_all_readers(const knowhow_ask_shown *shown, const knowhow_receipt *receipt, core_buf_t *buffer) {
    const knowhow_receipts *receipts = shown->facts->receipts;
    uint32_t count = receipts->reader_count < KNOWHOW_KEEP_READERS ? receipts->reader_count : KNOWHOW_KEEP_READERS;
    for (uint32_t place = 0; place < count; place++) {
        if ((receipt->readers & ((uint64_t)1u << place)) == 0u) continue;
        if (!knowhow_columns_add_reader(buffer, house_roles_name(shown->facts->roles, receipts->readers[place]),
                                        receipts->readers[place])) return true;
    }
    return false;
}

static core_str_t build_readers(const knowhow_ask_shown *shown) {
    const knowhow_receipt *receipt = knowhow_keep_receipt(shown->facts->receipts, shown->article->article);
    core_buf_t buffer;
    if (shown->caller.role != HOUSE_ROLE_OWNER || receipt == NULL || receipt->readers == 0u) return (core_str_t){NULL, 0};
    if (!core_buf_init(&buffer, shown->scratch->tags, sizeof shown->scratch->tags)) return (core_str_t){NULL, 0};
    if (add_all_readers(shown, receipt, &buffer) && core_buf_len(&buffer) > 0u) {
        core_buf_put_str(&buffer, core_str_from_cstr(" ..."));
    }
    return core_buf_str(&buffer);
}

static bool may_change(const knowhow_ask_shown *shown) {
    house_article_facts facts = {.access = shown->article->access};
    house_knowhow_ask ask = {.article = &facts, .action = HOUSE_KNOWHOW_UPDATE};
    return house_access_knowhow(&shown->caller, &ask).answer == HOUSE_ALLOWED;
}

static void put_data_links(rows *builder, const knowhow_ask_shown *shown) {
    const knowhow_keep_article *article = shown->article;
    uint32_t count = knowhow_keep_links(article);
    knowhow_keep_parts parts;
    for (uint32_t place = 0; place < count; place++) {
        const knowhow_keep_article *target = knowhow_keep_find(shown->facts->book, article->marks.links[place]);
        knowhow_columns_link_item item;
        if (target == NULL || !link_shown(shown, target)) continue;
        fill_link_item(shown, target, &item, &parts);
        knowhow_columns_put_link_row(builder, &item);
    }
}

void knowhow_ask_fill_article_data(rows *builder, const void *subject) {
    const knowhow_ask_shown *shown = subject;
    const knowhow_keep_marks *marks = &shown->article->marks;
    knowhow_columns_article row;
    knowhow_columns_detail detail = {
        .article = &row, .steps = shown->parts.parts[KNOWHOW_PART_STEPS], .body = shown->parts.parts[KNOWHOW_PART_BODY],
        .checker_name = house_roles_name(shown->facts->roles, marks->checker), .readers = build_readers(shown),
        .plain_buf = shown->scratch->steps, .plain_room = sizeof shown->scratch->steps,
        .checker = marks->checker, .checked_version = marks->checked_version, .checked_day = marks->checked_day,
        .start_piece = shown->piece, .walked_out = &shown->scratch->offsets[0], .plain_out = &shown->scratch->offsets[1],
        .archived = marks->archived != 0u ? 1u : 0u, .may_change = may_change(shown) ? 1u : 0u};
    knowhow_ask_fill_article_row(shown, &row);
    knowhow_columns_put_detail(builder, &detail);
    put_data_links(builder, shown);
}
