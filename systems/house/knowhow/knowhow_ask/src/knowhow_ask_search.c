#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textfind/textfind.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { SEARCH_KEYS = 2 };

static const char *const search_keys[SEARCH_KEYS] = {"text", "offset"};
static const args_field text_field = {.name = "text", .missing = "text is required", .wrong = "text must be a string"};

typedef struct search_subject {
    const knowhow_ask_run *run;
    core_str_t needle;
    uint32_t count;
    uint32_t offset;
} search_subject;

static core_str_t slice_of(const knowhow_keep_parts *parts) {
    size_t length = KNOWHOW_KEEP_GAPS;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) length += parts->parts[part].len;
    return (core_str_t){parts->parts[KNOWHOW_PART_TITLE].ptr, length};
}

static bool text_of(const knowhow_ask_run *run, const knowhow_keep_article *article, knowhow_keep_parts *parts) {
    return knowhow_keep_text_of(run->facts.text, article->article, knowhow_keep_latest(article), parts);
}

static knowhow_ask_match match_of(const search_subject *search, uint32_t index) {
    const knowhow_keep_article *article = &search->run->facts.book->articles[index];
    knowhow_ask_match match = {.index = index & UINT16_MAX};
    knowhow_keep_parts parts;
    uint32_t *offsets = search->run->scratch->offsets;
    if (article->marks.archived != 0u || !knowhow_ask_may_see(search->run, article)) return match;
    if (!text_of(search->run, article, &parts)) return match;
    match.hits = textfind_all(slice_of(&parts), search->needle, offsets, KNOWHOW_ASK_HITS);
    for (uint32_t hit = 0; hit < match.hits; hit++) {
        if (offsets[hit] < parts.parts[KNOWHOW_PART_TITLE].len) match.title++;
    }
    return match;
}

static bool knowhow_ask_search_before(const void *context, uint32_t left, uint32_t right) {
    const knowhow_ask_match *matches = context;
    const knowhow_ask_match *first = &matches[left];
    const knowhow_ask_match *second = &matches[right];
    if ((first->title > 0u) != (second->title > 0u)) return first->title > 0u;
    if (first->hits != second->hits) return first->hits > second->hits;
    return first->index < second->index;
}

static void knowhow_ask_search_swap(void *context, uint32_t left, uint32_t right) {
    knowhow_ask_match *matches = context;
    knowhow_ask_match held = matches[left];
    matches[left] = matches[right];
    matches[right] = held;
}

static uint32_t collect(const search_subject *search) {
    knowhow_ask_match *matches = search->run->scratch->matches;
    knowhow_columns_order order = {.context = matches, .before = knowhow_ask_search_before, .swap = knowhow_ask_search_swap};
    uint32_t count = 0;
    for (uint32_t index = 0; index < knowhow_keep_count(search->run->facts.book); index++) {
        knowhow_ask_match match = match_of(search, index);
        if (match.hits == 0u) continue;
        matches[count] = match;
        count++;
    }
    (void)knowhow_columns_sort(&order, count);
    return count;
}

static void put_snippet(rows *builder, core_str_t slice, core_str_t needle) {
    uint32_t start = 0;
    uint32_t end = 0;
    if (!knowhow_columns_span(slice, needle, &start, &end)) return;
    rows_literal(builder, "   ");
    if (start > 0u) rows_literal(builder, "...");
    knowhow_ask_put_plain(builder, (core_str_t){slice.ptr + start, end - start});
    if (end < slice.len) rows_literal(builder, "...");
    rows_literal(builder, "\n");
}

static void put_match(rows *builder, const search_subject *search, const knowhow_ask_match *match) {
    const knowhow_keep_article *article = &search->run->facts.book->articles[match->index];
    knowhow_keep_parts parts;
    if (!text_of(search->run, article, &parts)) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->article);
    rows_literal(builder, " | ");
    knowhow_ask_put_plain(builder, parts.parts[KNOWHOW_PART_TITLE]);
    rows_literal(builder, " | ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, match->hits);
    rows_literal(builder, match->hits == KNOWHOW_ASK_HITS ? " or more hits\n" : (match->hits == 1u ? " hit\n" : " hits\n"));
    put_snippet(builder, slice_of(&parts), search->needle);
}

static void put_search_head(rows *builder, const search_subject *search) {
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Articles with \"");
    knowhow_ask_put_plain(builder, search->needle);
    rows_literal(builder, "\": ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, search->count);
    rows_literal(builder, " (title hits first, then the most hits)\n");
}

static void fill_search(rows *builder, const void *subject) {
    const search_subject *search = subject;
    uint32_t index = search->offset;
    put_search_head(builder, search);
    for (; index < search->count && index - search->offset < KNOWHOW_ASK_SEARCH_PAGE; index++) {
        rows mark = *builder;
        put_match(builder, search, &search->run->scratch->matches[index]);
        if (rows_shown(builder) <= KNOWHOW_ASK_PAGE_BYTES - KNOWHOW_ASK_PAGE_SLACK) continue;
        rows_restore(builder, &mark);
        break;
    }
    if (index >= search->count) return;
    rows_literal(builder, "More: ask again with offset ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, index);
    rows_literal(builder, ".\n");
}

static void read_needle(const knowhow_ask_run *run, search_subject *search) {
    if (args_string(run->reader, &text_field, &search->needle) != ARGS_GIVEN) return;
    if (search->needle.len == 0u || search->needle.len > KNOWHOW_ASK_NEEDLE_MAX || !knowhow_columns_text_holds(search->needle, false)) {
        args_fail(run->reader, "text must be 1 to 256 bytes of UTF-8 text without control characters");
    }
}

static void fill_search_data(rows *builder, const void *subject) {
    const search_subject *search = subject;
    knowhow_keep_parts parts;
    for (uint32_t index = search->offset; index < search->count; index++) {
        const knowhow_ask_match *match = &search->run->scratch->matches[index];
        const knowhow_keep_article *article = &search->run->facts.book->articles[match->index];
        knowhow_columns_hit row = {.article = article->article, .hits = match->hits, .needle = search->needle};
        if (knowhow_keep_latest(article) == NULL) continue;
        if (text_of(search->run, article, &parts)) {
            row.has_text = 1u;
            row.title = parts.parts[KNOWHOW_PART_TITLE];
            row.slice = slice_of(&parts);
        }
        knowhow_columns_put_hit(builder, &row);
    }
}

void knowhow_ask_search(const knowhow_ask_run *run) {
    search_subject search = {.run = run};
    rows_reply reply = {.fill = fill_search, .subject = &search, .fill_data = fill_search_data, .table = &knowhow_columns_found_table};
    if (knowhow_ask_allowed(run, HOUSE_KNOWHOW_SEARCH)) {
        knowhow_ask_known(run, search_keys, SEARCH_KEYS);
        read_needle(run, &search);
        (void)knowhow_ask_offset(run->reader, &search.offset);
    }
    if (knowhow_ask_refused(run)) return;
    search.count = collect(&search);
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}
