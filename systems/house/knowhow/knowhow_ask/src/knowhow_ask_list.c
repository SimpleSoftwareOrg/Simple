#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { LIST_KEYS = 5, HISTORY_KEYS = 1, NO_CATEGORY = 0xFFFF, ASCII_CASE = 0x20 };

static const char *const list_keys[LIST_KEYS] = {"category", "tag", "stale", "archived", "offset"};
static const char *const history_keys[HISTORY_KEYS] = {"article"};
static const args_field category_field = {.name = "category", .wrong = "category must be a number from 0 to 255",
                                          .bad = "category must be a number from 0 to 255", .low = 0, .high = KNOWHOW_CATEGORY_MAX};
static const args_field tag_field = {.name = "tag", .wrong = "tag must be a string"};
static const args_field stale_field = {.name = "stale", .wrong = "stale must be true or false"};
static const args_field archived_field = {.name = "archived", .wrong = "archived must be true or false"};

typedef struct list_subject {
    const knowhow_ask_run *run;
    core_str_t tag;
    uint32_t offset;
    int32_t today;
    uint16_t category;
    bool stale;
    bool archived;
} list_subject;

static unsigned char lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? byte | ASCII_CASE : byte;
}

static bool same_tag(core_str_t left, core_str_t right) {
    const unsigned char *left_bytes = (const unsigned char *)left.ptr;
    const unsigned char *right_bytes = (const unsigned char *)right.ptr;
    if (left.len != right.len) return false;
    for (size_t place = 0; place < left.len; place++) {
        if (lower(left_bytes[place]) != lower(right_bytes[place])) return false;
    }
    return true;
}

static bool tag_listed(core_str_t tags, core_str_t tag) {
    size_t start = 0;
    for (size_t place = 0; place <= tags.len; place++) {
        if (place < tags.len && tags.ptr[place] != ',') continue;
        if (same_tag((core_str_t){tags.ptr + start, place - start}, tag)) return true;
        start = place + 1u;
    }
    return false;
}

static bool listed(const list_subject *list, const knowhow_keep_article *article, knowhow_keep_parts *parts) {
    bool has_text = knowhow_keep_text_of(list->run->facts.text, article->article, knowhow_keep_latest(article), parts);
    if (!has_text) memset(parts, 0, sizeof *parts);
    if (!knowhow_ask_may_see(list->run, article) || (article->marks.archived != 0u) != list->archived) return false;
    if (list->stale && !knowhow_columns_stale(article->marks.checked_day, article->created_us, list->today)) return false;
    if (list->category != NO_CATEGORY && article->category != list->category) return false;
    return list->tag.len == 0u || (has_text && tag_listed(parts->parts[KNOWHOW_PART_TAGS], list->tag));
}

static void put_flags(rows *builder, const list_subject *list, const knowhow_keep_article *article) {
    if (knowhow_columns_stale(article->marks.checked_day, article->created_us, list->today)) rows_literal(builder, " | stale");
    if (article->marks.archived != 0u) rows_literal(builder, " | archived");
    if (knowhow_keep_required(article)) rows_literal(builder, " | required reading");
}

static void put_article(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                        const knowhow_keep_parts *parts) {
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->article);
    rows_literal(builder, " | ");
    if (parts->parts[KNOWHOW_PART_TITLE].len == 0u) rows_literal(builder, "(text not available)");
    knowhow_ask_put_plain(builder, parts->parts[KNOWHOW_PART_TITLE]);
    rows_literal(builder, " | category ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->category);
    rows_literal(builder, " | ");
    knowhow_ask_put_access(builder, article->access);
    rows_literal(builder, " | version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, article->latest);
    rows_literal(builder, " | ");
    knowhow_ask_put_time(builder, article->changed_us);
    rows_literal(builder, " by ");
    knowhow_ask_put_name(builder, list->run->facts.roles, knowhow_keep_latest(article)->editor);
    put_flags(builder, list, article);
    rows_literal(builder, "\n");
}

static bool put_listed(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                       const knowhow_keep_parts *parts) {
    rows mark = *builder;
    put_article(builder, list, article, parts);
    if (rows_shown(builder) <= KNOWHOW_ASK_PAGE_BYTES - KNOWHOW_ASK_PAGE_SLACK) return true;
    rows_restore(builder, &mark);
    return false;
}

static void put_more(rows *builder, uint32_t next) {
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "More: ask again with offset ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, next);
    rows_literal(builder, ".\n");
}

static void fill_list(rows *builder, const void *subject) {
    const list_subject *list = subject;
    const knowhow_book *book = list->run->facts.book;
    knowhow_keep_parts parts = {0};
    uint32_t seen = 0;
    uint32_t shown = 0;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Know-how articles (number | title | category | access | version | changed):\n");
    for (uint32_t index = 0; index < knowhow_keep_count(book); index++) {
        if (!listed(list, &book->articles[index], &parts)) continue;
        seen++;
        if (seen <= list->offset) continue;
        if (shown == KNOWHOW_ASK_LIST_PAGE || !put_listed(builder, list, &book->articles[index], &parts)) {
            put_more(builder, list->offset + shown);
            return;
        }
        shown++;
    }
    if (shown == 0u) rows_literal(builder, "No article matches.\n");
}

static void read_filters(const knowhow_ask_run *run, list_subject *list) {
    uint64_t category = 0;
    if (args_u64(run->reader, &category_field, &category) == ARGS_GIVEN) list->category = category & UINT16_MAX;
    if (args_string(run->reader, &tag_field, &list->tag) != ARGS_GIVEN) list->tag = (core_str_t){NULL, 0};
    if (list->tag.len > KNOWHOW_ASK_TAG_MAX || !knowhow_ask_text_holds(list->tag, false)) {
        args_fail(run->reader, "tag must be 1 to 64 bytes of UTF-8 text without control characters");
    }
    (void)args_bool(run->reader, &stale_field, &list->stale);
    (void)args_bool(run->reader, &archived_field, &list->archived);
    (void)knowhow_ask_offset(run->reader, &list->offset);
}

static uint8_t knowhow_ask_list_flag(bool holds) {
    return holds ? 1u : 0u;
}

static void fill_marks(const list_subject *list, const knowhow_keep_article *article, knowhow_columns_article *row) {
    const knowhow_keep_marks *marks = &article->marks;
    bool named = knowhow_keep_named(article, list->run->caller.person);
    bool asked = marks->everyone != 0u || marks->roles != 0u || marks->positions != 0u || named;
    row->owners_only = knowhow_ask_list_flag(article->access == KNOWHOW_ACCESS_OWNERS);
    row->checked = knowhow_ask_list_flag(marks->checked_day != 0);
    row->stale = knowhow_ask_list_flag(knowhow_columns_stale(marks->checked_day, article->created_us, list->today));
    row->asked = knowhow_ask_list_flag(asked);
    if (asked) {
        row->read = knowhow_ask_list_flag(knowhow_keep_has_read(list->run->facts.receipts, article->article, article->latest,
                                                                list->run->caller.person));
    }
    row->everyone = knowhow_ask_list_flag(marks->everyone != 0u);
    row->you = knowhow_ask_list_flag(named);
    row->bar = knowhow_ask_list_flag((marks->roles & KNOWHOW_ROLE_BAR) != 0u);
    row->door = knowhow_ask_list_flag((marks->roles & KNOWHOW_ROLE_DOOR) != 0u);
    row->positions = knowhow_ask_list_flag(marks->positions != 0u);
}

static void put_data_row(rows *builder, const list_subject *list, const knowhow_keep_article *article,
                         const knowhow_keep_parts *parts) {
    const knowhow_keep_version *latest = knowhow_keep_latest(article);
    knowhow_columns_article row = {0};
    if (latest == NULL) return;
    row.title = parts->parts[KNOWHOW_PART_TITLE];
    row.tags = parts->parts[KNOWHOW_PART_TAGS];
    row.editor_name = house_roles_name(list->run->facts.roles, latest->editor);
    row.article = article->article;
    row.version = article->latest;
    row.editor = latest->editor;
    row.changed_day = knowhow_columns_today(article->changed_us);
    row.has_text = knowhow_ask_list_flag(parts->parts[KNOWHOW_PART_TITLE].ptr != NULL);
    fill_marks(list, article, &row);
    knowhow_columns_put_article(builder, &row);
}

static void fill_list_data(rows *builder, const void *subject) {
    const list_subject *list = subject;
    const knowhow_book *book = list->run->facts.book;
    knowhow_keep_parts parts = {0};
    uint32_t seen = 0;
    for (uint32_t index = 0; index < knowhow_keep_count(book); index++) {
        if (!listed(list, &book->articles[index], &parts)) continue;
        seen++;
        if (seen <= list->offset) continue;
        put_data_row(builder, list, &book->articles[index], &parts);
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
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

typedef struct history_subject {
    const knowhow_ask_run *run;
    const knowhow_keep_article *article;
} history_subject;

static void put_version(rows *builder, const history_subject *history, const knowhow_keep_version *version) {
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, version->number);
    rows_literal(builder, " | ");
    knowhow_ask_put_time(builder, version->time_us);
    rows_literal(builder, " | ");
    knowhow_ask_put_name(builder, history->run->facts.roles, version->editor);
    rows_literal(builder, " | ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, knowhow_keep_total(version->sizes));
    rows_literal(builder, " bytes | text ");
    rows_literal(builder, knowhow_ask_store_state(history->run->facts.book, version, history->run->head->time_us));
    rows_literal(builder, (version->flags & KNOWHOW_FLAG_RESTORED) != 0u ? " | restores an earlier version\n" : "\n");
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
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    history.article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_HISTORY);
    if (history.article != NULL) knowhow_ask_known(run, history_keys, HISTORY_KEYS);
    if (knowhow_ask_refused(run)) return;
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}
