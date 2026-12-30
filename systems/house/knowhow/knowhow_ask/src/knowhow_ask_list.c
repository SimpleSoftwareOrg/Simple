#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { LIST_KEYS = 7, HISTORY_KEYS = 1, NO_CATEGORY = 0xFFFF };

static const char *const list_keys[LIST_KEYS] = {"category", "tag", "stale", "archived", "to_read", "newest", "offset"};
static const char *const history_keys[HISTORY_KEYS] = {"article"};
static const args_field category_field = {.name = "category", .wrong = "category must be a number from 0 to 255",
                                          .bad = "category must be a number from 0 to 255", .low = 0, .high = KNOWHOW_CATEGORY_MAX};
static const args_field tag_field = {.name = "tag", .wrong = "tag must be a string"};
static const args_field stale_field = {.name = "stale", .wrong = "stale must be true or false"};
static const args_field archived_field = {.name = "archived", .wrong = "archived must be true or false"};
static const args_field to_read_field = {.name = "to_read", .wrong = "to_read must be true or false"};
static const args_field newest_field = {.name = "newest", .wrong = "newest must be true or false"};

typedef struct list_subject {
    const knowhow_ask_run *run;
    core_str_t tag;
    uint32_t count;
    uint32_t offset;
    int32_t today;
    uint16_t category;
    bool stale;
    bool archived;
    bool to_read;
    bool newest;
} list_subject;

static bool knowhow_ask_list_text_of(const list_subject *list, const knowhow_keep_article *article, knowhow_keep_parts *parts) {
    list->run->scratch->offsets[0]++;
    return knowhow_keep_text_of(list->run->facts.text, article->article, knowhow_keep_latest(article), parts);
}

static bool knowhow_ask_list_needs_read(const list_subject *list, const knowhow_keep_article *article) {
    uint32_t person = list->run->caller.person;
    if (!knowhow_keep_asked_of(article, person)) return false;
    return !knowhow_keep_has_read(list->run->facts.receipts, article->article, article->latest, person);
}

static bool knowhow_ask_list_tag_ok(const list_subject *list, const knowhow_keep_article *article) {
    knowhow_keep_parts parts = {0};
    if (list->tag.len == 0u) return true;
    if (!knowhow_ask_list_text_of(list, article, &parts)) return false;
    return knowhow_columns_tag_listed(parts.parts[KNOWHOW_PART_TAGS], list->tag);
}

static bool knowhow_ask_list_matches(const list_subject *list, const knowhow_keep_article *article) {
    if (!knowhow_ask_may_see(list->run, article)) return false;
    if ((article->marks.archived != 0u) != list->archived) return false;
    if (list->stale && !knowhow_columns_stale(article->marks.checked_day, article->created_us, list->today)) return false;
    if (list->category != NO_CATEGORY && article->category != list->category) return false;
    if (list->to_read && !knowhow_ask_list_needs_read(list, article)) return false;
    return knowhow_ask_list_tag_ok(list, article);
}

static bool knowhow_ask_list_before(const void *context, uint32_t left, uint32_t right) {
    const list_subject *list = context;
    const knowhow_book *book = list->run->facts.book;
    const knowhow_ask_match *matches = list->run->scratch->matches;
    const knowhow_keep_article *first = &book->articles[matches[left].index];
    const knowhow_keep_article *second = &book->articles[matches[right].index];
    list->run->scratch->offsets[1]++;
    if (first->changed_us != second->changed_us) return first->changed_us > second->changed_us;
    return first->article > second->article;
}

static void knowhow_ask_list_swap(void *context, uint32_t left, uint32_t right) {
    const list_subject *list = context;
    knowhow_ask_match *matches = list->run->scratch->matches;
    knowhow_ask_match held = matches[left];
    matches[left] = matches[right];
    matches[right] = held;
}

static uint32_t knowhow_ask_list_collect(list_subject *list) {
    const knowhow_book *book = list->run->facts.book;
    knowhow_ask_match *matches = list->run->scratch->matches;
    knowhow_columns_order order = {.context = list, .before = knowhow_ask_list_before, .swap = knowhow_ask_list_swap};
    uint32_t count = 0;
    uint32_t total = knowhow_keep_count(book);
    for (uint32_t index = 0; index < total && count < KNOWHOW_KEEP_ARTICLES; index++) {
        if (!knowhow_ask_list_matches(list, &book->articles[index])) continue;
        matches[count].index = core_at_most_u16(index, KNOWHOW_KEEP_ARTICLES - 1u);
        count++;
    }
    if (list->newest) knowhow_columns_sort(&order, count);
    return count;
}

static void put_article(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                        const knowhow_keep_parts *parts) {
    knowhow_columns_list_line line = {
        .title = parts->parts[KNOWHOW_PART_TITLE], .editor_name = house_roles_name(list->run->facts.roles, knowhow_keep_latest(article)->editor),
        .changed_us = article->changed_us, .article = article->article, .version = article->latest,
        .editor = knowhow_keep_latest(article)->editor, .category = article->category,
        .owners_only = article->access == KNOWHOW_ACCESS_OWNERS ? 1u : 0u,
        .stale = knowhow_columns_stale(article->marks.checked_day, article->created_us, list->today) ? 1u : 0u,
        .archived = article->marks.archived != 0u ? 1u : 0u, .required = knowhow_keep_required(article) ? 1u : 0u};
    knowhow_columns_put_list_line(builder, &line);
}

static bool put_listed(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                       const knowhow_keep_parts *parts) {
    rows mark = *builder;
    put_article(builder, list, article, parts);
    if (rows_shown(builder) <= KNOWHOW_ASK_PAGE_BYTES - KNOWHOW_ASK_PAGE_SLACK) return true;
    rows_restore(builder, &mark);
    return false;
}

static bool knowhow_ask_list_emit(rows *builder, const list_subject *list, uint32_t place, uint32_t shown) {
    const knowhow_keep_article *article = &list->run->facts.book->articles[list->run->scratch->matches[place].index];
    knowhow_keep_parts parts = {0};
    if (shown == KNOWHOW_ASK_LIST_PAGE) return false;
    if (!knowhow_ask_list_text_of(list, article, &parts)) memset(&parts, 0, sizeof parts);
    return put_listed(builder, list, article, &parts);
}

static void fill_list(rows *builder, const void *subject) {
    const list_subject *list = subject;
    uint32_t shown = 0;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Know-how articles (number | title | category | access | version | changed):\n");
    for (uint32_t place = list->offset; place < list->count; place++) {
        if (!knowhow_ask_list_emit(builder, list, place, shown)) {
            knowhow_columns_put_list_more(builder, list->offset + shown);
            return;
        }
        shown++;
    }
    if (shown == 0u) rows_literal(builder, "No article matches.\n");
}

static void read_filters(const knowhow_ask_run *run, list_subject *list) {
    uint64_t category = 0;
    if (args_u64(run->reader, &category_field, &category) == ARGS_GIVEN) list->category = core_at_most_u16(category, KNOWHOW_CATEGORY_MAX);
    if (args_string(run->reader, &tag_field, &list->tag) != ARGS_GIVEN) list->tag = (core_str_t){NULL, 0};
    if (list->tag.len > KNOWHOW_ASK_TAG_MAX || !knowhow_columns_text_holds(list->tag, false)) {
        args_fail(run->reader, "tag must be 1 to 64 bytes of UTF-8 text without control characters");
    }
    list->stale = args_bool_or(run->reader, &stale_field, false);
    list->archived = args_bool_or(run->reader, &archived_field, false);
    list->to_read = args_bool_or(run->reader, &to_read_field, false);
    if (!args_failing(run->reader) && list->to_read && list->archived) {
        args_fail(run->reader, "to_read cannot be given with archived");
    }
    list->newest = args_bool_or(run->reader, &newest_field, false);
    list->offset = knowhow_ask_offset(run->reader);
}

static uint8_t knowhow_ask_list_flag(bool holds) {
    return holds ? 1u : 0u;
}

static void fill_marks(const knowhow_ask_shown *shown, knowhow_columns_article *row) {
    const knowhow_keep_article *article = shown->article;
    const knowhow_keep_marks *marks = &article->marks;
    bool named = knowhow_keep_named(article, shown->caller.person);
    bool asked = knowhow_keep_asked_of(article, shown->caller.person);
    row->owners_only = knowhow_ask_list_flag(article->access == KNOWHOW_ACCESS_OWNERS);
    row->checked = knowhow_ask_list_flag(marks->checked_day != 0);
    row->stale = knowhow_ask_list_flag(knowhow_columns_stale(marks->checked_day, article->created_us, shown->today));
    row->asked = knowhow_ask_list_flag(asked);
    if (asked) {
        row->read = knowhow_ask_list_flag(knowhow_keep_has_read(shown->facts->receipts, article->article, article->latest,
                                                                shown->caller.person));
    }
    row->everyone = knowhow_ask_list_flag(marks->everyone != 0u);
    row->you = knowhow_ask_list_flag(named);
    row->bar = knowhow_ask_list_flag((marks->roles & KNOWHOW_ROLE_BAR) != 0u);
    row->door = knowhow_ask_list_flag((marks->roles & KNOWHOW_ROLE_DOOR) != 0u);
    row->positions = knowhow_ask_list_flag(marks->positions != 0u);
}

void knowhow_ask_fill_article_row(const knowhow_ask_shown *shown, knowhow_columns_article *row) {
    const knowhow_keep_version *version = shown->version;
    memset(row, 0, sizeof *row);
    if (version == NULL) return;
    row->title = shown->parts.parts[KNOWHOW_PART_TITLE];
    row->tags = shown->parts.parts[KNOWHOW_PART_TAGS];
    row->editor_name = house_roles_name(shown->facts->roles, version->editor);
    row->article = shown->article->article;
    row->version = version->number;
    row->editor = version->editor;
    row->changed_day = knowhow_columns_today(version->time_us);
    row->has_text = knowhow_ask_list_flag(shown->parts.parts[KNOWHOW_PART_TITLE].ptr != NULL);
    fill_marks(shown, row);
}

static void put_data_row(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                         const knowhow_keep_parts *parts) {
    knowhow_ask_shown shown = {.facts = &list->run->facts, .article = article, .version = knowhow_keep_latest(article),
                               .parts = *parts, .today = list->today, .caller = list->run->caller};
    knowhow_columns_article row;
    if (shown.version == NULL) return;
    knowhow_ask_fill_article_row(&shown, &row);
    knowhow_columns_put_article(builder, &row);
}

static void fill_list_data(rows *builder, const void *subject) {
    const list_subject *list = subject;
    const knowhow_book *book = list->run->facts.book;
    const knowhow_ask_match *matches = list->run->scratch->matches;
    knowhow_keep_parts parts = {0};
    for (uint32_t place = list->offset; place < list->count; place++) {
        const knowhow_keep_article *article = &book->articles[matches[place].index];
        if (!knowhow_ask_list_text_of(list, article, &parts)) memset(&parts, 0, sizeof parts);
        put_data_row(builder, list, article, &parts);
    }
}

void knowhow_ask_list(const knowhow_ask_run *run) {
    list_subject list = {.run = run, .category = NO_CATEGORY, .today = knowhow_columns_today(run->head->time_us)};
    rows_reply reply = {.fill = fill_list, .subject = &list, .fill_data = fill_list_data, .table = &knowhow_columns_list_table};
    if (knowhow_ask_allowed(run, HOUSE_KNOWHOW_LIST)) {
        knowhow_ask_known(run, list_keys, LIST_KEYS);
        read_filters(run, &list);
    }
    if (knowhow_ask_refused(run)) return;
    run->scratch->offsets[0] = 0;
    run->scratch->offsets[1] = 0;
    list.count = knowhow_ask_list_collect(&list);
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

typedef struct history_subject {
    const knowhow_ask_run *run;
    const knowhow_keep_article *article;
} history_subject;

static void put_version(rows *builder, const history_subject *history, const knowhow_keep_version *version) {
    const char *state = knowhow_ask_store_state(history->run->facts.book, version, history->run->head->time_us);
    knowhow_columns_version_line line = {
        .editor_name = house_roles_name(history->run->facts.roles, version->editor),
        .store_state = core_str_from_cstr(state), .time_us = version->time_us, .version = version->number,
        .editor = version->editor, .total_bytes = knowhow_keep_total(version->sizes),
        .restored = (version->flags & KNOWHOW_FLAG_RESTORED) != 0u ? 1u : 0u};
    knowhow_columns_put_version_line_item(builder, &line);
}

static void fill_history(rows *builder, const void *subject) {
    const history_subject *history = subject;
    const knowhow_keep_article *article = history->article;
    knowhow_keep_parts parts = {0};
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "History of article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->article);
    if (knowhow_keep_text_of(history->run->facts.text, article->article, knowhow_keep_latest(article), &parts)) {
        rows_literal(builder, ": ");
        knowhow_ask_put_plain(builder, parts.parts[KNOWHOW_PART_TITLE]);
    }
    rows_literal(builder, " (newest first; the last 32 versions are kept)\n");
    for (uint32_t kept = knowhow_keep_kept(article); kept > 0u; kept--) put_version(builder, history, &article->versions[kept - 1u]);
}

void knowhow_ask_history(const knowhow_ask_run *run) {
    uint32_t number = 0;
    history_subject history = {.run = run};
    rows_reply reply = {.fill = fill_history, .subject = &history};
    number = knowhow_ask_id(run->reader, "article", true);
    history.article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_HISTORY);
    if (history.article != NULL) knowhow_ask_known(run, history_keys, HISTORY_KEYS);
    if (knowhow_ask_refused(run)) return;
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}
