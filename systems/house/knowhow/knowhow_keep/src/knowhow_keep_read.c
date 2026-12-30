#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"
#include "systems/house/shared/house_access/house_access.h"

enum {
    KNOWHOW_KEEP_ID_ROOM = 16,
    KNOWHOW_KEEP_TEN = 10,
    KNOWHOW_KEEP_ZERO = '0',
    KNOWHOW_KEEP_ADDRESS_NUMBERS = 3,
    KNOWHOW_KEEP_MATCH_MASK = 0x7FFFu,
    KNOWHOW_KEEP_MATCH_UNREAD = 0x8000u
};

typedef struct knowhow_keep_shown {
    const knowhow_keep_read *read;
    const knowhow_keep_article *article;
    house_caller caller;
    uint32_t count;
    uint32_t unread;
} knowhow_keep_shown;

static bool knowhow_keep_opens(const knowhow_keep_read *read, house_caller *caller) {
    if (read == NULL || read->roles == NULL || read->book == NULL || read->text == NULL) return false;
    if (read->receipts == NULL || read->scratch == NULL) return false;
    if (read->looks) return read->person == 0u;
    call_ticket ticket = {.person = read->person, .caller = CALL_CALLER_PERSON};
    *caller = house_roles_caller(read->roles, &ticket);
    return house_access_knowhow_opens(caller);
}

static bool knowhow_keep_may_see(const knowhow_keep_read *read, const house_caller *caller, const knowhow_keep_article *article) {
    if (read->looks) return article->access == KNOWHOW_ACCESS_STAFF || article->access == KNOWHOW_ACCESS_OWNERS;
    house_article_facts facts = {.access = article->access};
    house_knowhow_ask ask = {.article = &facts, .action = HOUSE_KNOWHOW_GET};
    return house_access_knowhow(caller, &ask).answer == HOUSE_ALLOWED;
}

static bool knowhow_keep_asks(const knowhow_keep_read *read, const knowhow_keep_article *article) {
    return !read->looks && knowhow_keep_asked_of(article, read->person);
}

static bool knowhow_keep_unread(const knowhow_keep_read *read, const knowhow_keep_article *article) {
    if (!knowhow_keep_asks(read, article)) return false;
    return !knowhow_keep_has_read(read->receipts, article->article, article->latest, read->person);
}

static bool knowhow_keep_want_valid(knowhow_keep_want want) {
    return want == KNOWHOW_KEEP_WANT_ALL || want == KNOWHOW_KEEP_WANT_TO_READ || want == KNOWHOW_KEEP_WANT_REST;
}

static uint32_t knowhow_keep_match_index(uint16_t entry) {
    return entry & KNOWHOW_KEEP_MATCH_MASK;
}

static bool knowhow_keep_row_before(const void *context, uint32_t left, uint32_t right) {
    const knowhow_keep_read *read = context;
    const knowhow_keep_article *first = &read->book->articles[knowhow_keep_match_index(read->scratch->matches[left])];
    const knowhow_keep_article *second = &read->book->articles[knowhow_keep_match_index(read->scratch->matches[right])];
    if (first->changed_us != second->changed_us) return first->changed_us > second->changed_us;
    return first->article > second->article;
}

static void knowhow_keep_row_swap(void *context, uint32_t left, uint32_t right) {
    const knowhow_keep_read *read = context;
    uint16_t held = read->scratch->matches[left];
    read->scratch->matches[left] = read->scratch->matches[right];
    read->scratch->matches[right] = held;
}

static bool knowhow_keep_pick_row(const knowhow_keep_read *read, const knowhow_keep_article *article, bool *unread) {
    *unread = knowhow_keep_unread(read, article);
    if (read->to_read == KNOWHOW_KEEP_WANT_TO_READ) return *unread;
    if (read->to_read == KNOWHOW_KEEP_WANT_REST) return !*unread;
    return true;
}

static uint32_t knowhow_keep_select(const knowhow_keep_read *read, const house_caller *caller, uint32_t *unread_count) {
    knowhow_keep_read sorted = *read;
    knowhow_columns_order order = {.context = &sorted, .before = knowhow_keep_row_before, .swap = knowhow_keep_row_swap};
    uint32_t total = knowhow_keep_count(read->book);
    uint32_t count = 0;
    *unread_count = 0;
    for (uint32_t index = 0; index < total && count < KNOWHOW_KEEP_ARTICLES; index++) {
        const knowhow_keep_article *article = &read->book->articles[index];
        bool unread = false;
        if (article->marks.archived != 0u || !knowhow_keep_may_see(read, caller, article)) continue;
        bool picked = knowhow_keep_pick_row(read, article, &unread);
        *unread_count += unread ? 1u : 0u;
        if (!picked) continue;
        uint32_t entry = (index & KNOWHOW_KEEP_MATCH_MASK) | (unread ? KNOWHOW_KEEP_MATCH_UNREAD : 0u);
        read->scratch->matches[count] = entry & UINT16_MAX;
        count++;
    }
    (void)knowhow_columns_sort(&order, count);
    return count;
}

static uint8_t knowhow_keep_flag(bool holds) {
    return holds ? 1u : 0u;
}

static void knowhow_keep_describe_base(const knowhow_keep_read *read, const knowhow_keep_article *article, knowhow_columns_article *row,
                                       knowhow_keep_parts *parts) {
    const knowhow_keep_version *version = knowhow_keep_latest(article);
    memset(parts, 0, sizeof *parts);
    *row = (knowhow_columns_article){.article = article->article, .version = article->latest};
    row->has_text = knowhow_keep_flag(version != NULL && knowhow_keep_text_of(read->text, article->article, version, parts));
    row->title = parts->parts[KNOWHOW_PART_TITLE];
    row->tags = parts->parts[KNOWHOW_PART_TAGS];
    row->changed_day = knowhow_columns_today(article->changed_us);
    row->today_day = read->now_utc > 0 ? knowhow_columns_day(read->now_utc) : 0;
    row->owners_only = knowhow_keep_flag(article->access == KNOWHOW_ACCESS_OWNERS);
    row->asked = knowhow_keep_flag(knowhow_keep_asks(read, article));
    row->everyone = knowhow_keep_flag(article->marks.everyone != 0u);
    row->you = knowhow_keep_flag(knowhow_keep_named(article, read->person));
    row->bar = knowhow_keep_flag((article->marks.roles & KNOWHOW_ROLE_BAR) != 0u);
    row->door = knowhow_keep_flag((article->marks.roles & KNOWHOW_ROLE_DOOR) != 0u);
    row->positions = knowhow_keep_flag(article->marks.positions != 0u);
}

static void knowhow_keep_describe(const knowhow_keep_read *read, const knowhow_keep_article *article, knowhow_columns_article *row,
                                  knowhow_keep_parts *parts) {
    knowhow_keep_describe_base(read, article, row, parts);
    row->read = knowhow_keep_flag(!knowhow_keep_unread(read, article));
}

static void knowhow_keep_fill_list(rows *builder, const void *subject) {
    const knowhow_keep_shown *shown = subject;
    const knowhow_keep_read *read = shown->read;
    knowhow_columns_article row;
    knowhow_keep_parts parts;
    uint32_t first = read->before < shown->count ? read->before : shown->count;
    uint32_t rows_shown = shown->count - first < read->rows ? shown->count - first : read->rows;
    for (uint32_t place = first; place < first + rows_shown; place++) {
        uint16_t entry = read->scratch->matches[place];
        knowhow_keep_describe_base(read, &read->book->articles[knowhow_keep_match_index(entry)], &row, &parts);
        row.read = knowhow_keep_flag((entry & KNOWHOW_KEEP_MATCH_UNREAD) == 0u);
        row.to_read_count = shown->unread;
        knowhow_columns_put_page_row(builder, &row);
    }
    rows_rest(builder, KNOWHOW_COLUMNS_SHAPE_PAGE, shown->count - first - rows_shown);
}

bool knowhow_keep_list_collect(const knowhow_keep_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    knowhow_keep_shown shown = {.read = read};
    rows_reply reply = {.fill = knowhow_keep_fill_list, .subject = &shown};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !knowhow_keep_opens(read, &shown.caller)) return false;
    if (!knowhow_keep_want_valid(read->to_read) || read->rows == 0u || read->rows > ROWS_PAGE_ROWS) return false;
    shown.count = knowhow_keep_select(read, &shown.caller, &shown.unread);
    return rows_collect(&reply, place, capacity, bytes);
}

static bool knowhow_keep_id_is(uint32_t article, core_str_t after) {
    char digits[KNOWHOW_KEEP_ID_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) return false;
    core_buf_put_u64(&buffer, article);
    return core_str_eq(core_buf_str(&buffer), after);
}

bool knowhow_keep_list_before(const knowhow_keep_read *read, core_str_t after, uint32_t *before) {
    house_caller caller;
    if (before == NULL) return false;
    *before = 0;
    if (!knowhow_keep_opens(read, &caller) || !knowhow_keep_want_valid(read->to_read)) return false;
    uint32_t unread = 0;
    uint32_t count = knowhow_keep_select(read, &caller, &unread);
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!knowhow_keep_id_is(read->book->articles[knowhow_keep_match_index(read->scratch->matches[index])].article, after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}

static void knowhow_keep_fill_links(rows *builder, const knowhow_keep_shown *shown) {
    uint32_t count = knowhow_keep_links(shown->article);
    for (uint32_t place = 0; place < count; place++) {
        const knowhow_keep_article *target = knowhow_keep_find(shown->read->book, shown->article->marks.links[place]);
        knowhow_keep_parts parts = {0};
        if (target == NULL || target->marks.archived != 0u || !knowhow_keep_may_see(shown->read, &shown->caller, target)) continue;
        knowhow_columns_link_item item = {.article = target->article};
        const knowhow_keep_version *version = knowhow_keep_latest(target);
        item.has_text = knowhow_keep_flag(version != NULL && knowhow_keep_text_of(shown->read->text, target->article, version, &parts));
        item.title = parts.parts[KNOWHOW_PART_TITLE];
        knowhow_columns_put_page_link(builder, &item);
    }
}

static bool knowhow_keep_receipts_full(const knowhow_receipts *receipts, uint32_t article, uint32_t person) {
    if (receipts == NULL || !knowhow_keep_reader_room(receipts, person)) return true;
    return knowhow_keep_receipt(receipts, article) == NULL && receipts->count >= KNOWHOW_KEEP_ARTICLES;
}

static bool knowhow_keep_may_press(const knowhow_keep_read *read, const knowhow_keep_article *article, const knowhow_columns_article *row) {
    const knowhow_keep_version *version = knowhow_keep_latest(article);
    if (!read->may_press || read->looks || read->person == 0u) return false;
    if (row->has_text == 0u || version == NULL || version->number != article->latest || article->latest == 0u) return false;
    return !knowhow_keep_receipts_full(read->receipts, article->article, read->person);
}

static void knowhow_keep_fill_article(rows *builder, const void *subject) {
    const knowhow_keep_shown *shown = subject;
    knowhow_columns_article row;
    knowhow_keep_parts parts;
    knowhow_keep_describe(shown->read, shown->article, &row, &parts);
    knowhow_columns_page page = {.article = &row, .steps = parts.parts[KNOWHOW_PART_STEPS], .body = parts.parts[KNOWHOW_PART_BODY],
                                 .plain = shown->read->scratch->plain, .plain_room = sizeof shown->read->scratch->plain,
                                 .line = shown->read->line, .begun = shown->read->begun, .archived = shown->article->marks.archived};
    page.may_press = knowhow_keep_flag(knowhow_keep_may_press(shown->read, shown->article, &row));
    page.has_read = knowhow_keep_flag(knowhow_keep_has_read(shown->read->receipts, shown->article->article,
                                                            shown->article->latest, shown->read->person));
    knowhow_columns_put_page(builder, &page);
    knowhow_keep_fill_links(builder, shown);
}

static const knowhow_keep_article *knowhow_keep_seen_by(const knowhow_keep_read *read, const house_caller *caller) {
    const knowhow_keep_article *article = knowhow_keep_find(read->book, read->article);
    return article != NULL && knowhow_keep_may_see(read, caller, article) ? article : NULL;
}

bool knowhow_keep_article_collect(const knowhow_keep_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    knowhow_keep_shown shown = {.read = read};
    rows_reply reply = {.fill = knowhow_keep_fill_article, .subject = &shown};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !knowhow_keep_opens(read, &shown.caller)) return false;
    shown.article = knowhow_keep_seen_by(read, &shown.caller);
    return shown.article == NULL || rows_collect(&reply, place, capacity, bytes);
}

bool knowhow_keep_sees(const knowhow_keep_read *read) {
    house_caller caller;
    return knowhow_keep_opens(read, &caller) && knowhow_keep_seen_by(read, &caller) != NULL;
}

core_str_t knowhow_keep_title(const knowhow_keep_read *read) {
    house_caller caller;
    knowhow_keep_parts parts = {0};
    const knowhow_keep_article *article = knowhow_keep_opens(read, &caller) ? knowhow_keep_seen_by(read, &caller) : NULL;
    if (article == NULL) return (core_str_t){0};
    const bool has_text = knowhow_keep_text_of(read->text, article->article, knowhow_keep_latest(article), &parts);
    return has_text && parts.parts[KNOWHOW_PART_TITLE].len > 0u ? parts.parts[KNOWHOW_PART_TITLE] : core_str_from_cstr("(text not available)");
}

static bool knowhow_keep_number(core_str_t text, uint32_t *value) {
    uint32_t result = 0;
    if (text.ptr == NULL || text.len == 0u || text.ptr[0] == '0') return false;
    for (size_t place = 0; place < text.len; place++) {
        unsigned char letter = (unsigned char)text.ptr[place];
        if (letter < KNOWHOW_KEEP_ZERO || letter >= KNOWHOW_KEEP_ZERO + KNOWHOW_KEEP_TEN) return false;
        uint32_t digit = letter - KNOWHOW_KEEP_ZERO;
        if (result > (UINT32_MAX - digit) / KNOWHOW_KEEP_TEN) return false;
        result = result * KNOWHOW_KEEP_TEN + digit;
    }
    *value = result;
    return true;
}

bool knowhow_keep_from_text(core_str_t text, knowhow_keep_read *read) {
    uint32_t numbers[KNOWHOW_KEEP_ADDRESS_NUMBERS] = {0};
    bool more = true;
    if (read == NULL) return false;
    read->article = 0;
    read->line = 0;
    read->begun = 0;
    for (uint32_t count = 0; more; count++) {
        core_str_t head = {0};
        core_str_t tail = {0};
        more = core_str_split_once(text, core_str_from_cstr("."), &head, &tail);
        if (count == KNOWHOW_KEEP_ADDRESS_NUMBERS || !knowhow_keep_number(more ? head : text, &numbers[count])) return false;
        text = tail;
    }
    read->article = numbers[0];
    read->line = numbers[1];
    read->begun = numbers[2];
    return true;
}
