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
    bool stale = knowhow_columns_stale(shown->article->marks.checked_day, shown->article->created_us, shown->today);
    if (marks->checked_day == 0 && !stale) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    if (marks->checked_day == 0) {
        rows_literal(builder, "Never checked");
    } else {
        rows_literal(builder, "Checked ");
        knowhow_columns_put_day(builder, KNOWHOW_ASK_KEY_TEXT, marks->checked_day);
        rows_literal(builder, " by ");
        knowhow_ask_put_name(builder, shown->facts->roles, marks->checker);
        rows_literal(builder, " at version ");
        rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, marks->checked_version);
    }
    rows_literal(builder, stale ? "; stale: not checked for 180 days or more.\n" : ".\n");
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
    if (!read && !knowhow_ask_asked_of(article, shown->caller.person)) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, read ? "You marked version " : "You have not marked version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->latest);
    rows_literal(builder, read ? " read.\n" : " read; mark_knowhow_read records it.\n");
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

static void put_link(rows *builder, const knowhow_ask_shown *shown, const knowhow_keep_article *target) {
    knowhow_keep_parts parts;
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, target->article);
    rows_literal(builder, " ");
    if (knowhow_keep_text_of(shown->facts->text, target->article, knowhow_keep_latest(target), &parts)) {
        knowhow_ask_put_plain(builder, parts.parts[KNOWHOW_PART_TITLE]);
    } else {
        rows_literal(builder, "(text not available)");
    }
    if (target->marks.archived != 0u) rows_literal(builder, " (archived)");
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
