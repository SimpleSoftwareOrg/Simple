#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/pos/view_categories/src/view_categories_glue.h"


enum {
    GROUPS_LINE_BYTES = 2 * POS_NAME_BYTES + 24,
    GROUPS_PLACE_BYTES = 48,
    VIEW_CATEGORIES_END_LIMIT = 120,
    VIEW_CATEGORIES_END_ROOM = 128
};

typedef struct view_categories_end {
    char bytes[VIEW_CATEGORIES_END_ROOM];
    size_t used;
    bool over;
    uint8_t reserved[7];
} view_categories_end;

typedef struct view_categories_waits_out {
    rows *builder;
    view_categories_end *end;
    const core_str_t *old_name;
} view_categories_waits_out;

static const rows_field groups_columns[] = {
    {.name = "id", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_ID,
     .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "open", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_OPEN,
     .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "group"},
    {.name = "name", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_CATEGORY_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "words", .shape = VIEW_CATEGORIES_SHAPE_WAITING_ASKED, .key = VIEW_CATEGORIES_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Asked for"},
    {.name = "words", .shape = VIEW_CATEGORIES_SHAPE_WAITING_NOTE, .key = VIEW_CATEGORIES_PAGE_KEY_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Till"},
    {.name = "end_words", .shape = VIEW_CATEGORIES_SHAPE_WAITING, .key = VIEW_CATEGORIES_PAGE_KEY_END_WORDS,
     .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
};

static const rows_list groups_lists[] = {
    {.name = "asked", .shape = VIEW_CATEGORIES_SHAPE_WAITING_ASKED, .parent = VIEW_CATEGORIES_SHAPE_WAITING},
    {.name = "notes", .shape = VIEW_CATEGORIES_SHAPE_WAITING_NOTE, .parent = VIEW_CATEGORIES_SHAPE_WAITING},
};

const rows_table view_categories_waiting_table = {.columns = groups_columns,
                                                  .lists = groups_lists,
                                                  .shape = VIEW_CATEGORIES_SHAPE_WAITING,
                                                  .column_count = sizeof groups_columns / sizeof groups_columns[0],
                                                  .list_count = sizeof groups_lists / sizeof groups_lists[0]};

static bool groups_ok(const view_categories_read *read) {
    return read != NULL && read->menu != NULL && read->scratch != NULL && read->owner;
}

static size_t groups_waiting(const view_categories_read *read) {
    uint32_t *groups = read->scratch->keys;
    size_t count = view_categories_listed(read->menu, groups);
    size_t kept = 0;
    items_category_wish wish;
    for (size_t index = 0; index < count; index++) {
        if (!items_category_wished(read->menu, groups[index], &wish)) continue;
        groups[kept] = groups[index];
        kept++;
    }
    return kept;
}

static bool view_categories_end_blank(unsigned char byte) {
    return byte <= ' ' || byte == 0x7Fu;
}

static size_t view_categories_end_step(const unsigned char *bytes, size_t len) {
    size_t step = json_utf8_seq_len(bytes, len);
    return step == 0u ? 1u : step;
}

static size_t view_categories_end_cut(const unsigned char *bytes, size_t len) {
    size_t position = 0u;
    size_t word_end = 0u;
    size_t cut_blank = 0u;
    while (position < len) {
        size_t step = view_categories_end_step(bytes + position, len - position);
        bool blank = step == 1u && view_categories_end_blank(bytes[position]);
        if (blank) cut_blank = word_end;
        if (position + step > VIEW_CATEGORIES_END_LIMIT - 3u) break;
        if (!blank && bytes[position] != ',') word_end = position + step;
        position += step;
    }
    return cut_blank > 0u ? cut_blank : position;
}

static void view_categories_end_add(view_categories_end *end, core_str_t text) {
    size_t room;
    size_t take;
    if (text.len == 0u || text.ptr == NULL || end->over) return;
    if (end->used > 0u) {
        if (end->used + 2u > sizeof end->bytes) {
            end->over = true;
            return;
        }
        memcpy(end->bytes + end->used, ", ", 2u);
        end->used += 2u;
    }
    room = sizeof end->bytes - end->used;
    take = text.len <= room ? text.len : room;
    if (take > 0u) memcpy(end->bytes + end->used, text.ptr, take);
    end->used += take;
    if (text.len > take) end->over = true;
}

static void view_categories_end_emit(rows *builder, uint8_t key, view_categories_end *end) {
    size_t cut;
    if (end->used == 0u) return;
    if (!end->over && end->used <= VIEW_CATEGORIES_END_LIMIT) {
        view_categories_put_user(builder, key, (core_str_t){end->bytes, end->used});
        return;
    }
    cut = view_categories_end_cut((const unsigned char *)end->bytes, end->used);
    memcpy(end->bytes + cut, "\xE2\x80\xA6", 3u);
    view_categories_put_user(builder, key, (core_str_t){end->bytes, cut + 3u});
}

static void groups_line(rows *builder, uint16_t shape, core_str_t words, view_categories_end *end) {
    if (end != NULL) {
        view_categories_end_add(end, words);
        return;
    }
    rows_begin(builder, shape);
    view_categories_put_user(builder, VIEW_CATEGORIES_PAGE_KEY_WORDS, words);
}

static void groups_named(view_categories_waits_out out, core_str_t name) {
    char storage[GROUPS_LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr(out.end != NULL ? "New name " : "New name: "));
    core_buf_put_str(&line, name);
    if (out.old_name != NULL) {
        core_buf_put_str(&line, core_str_from_cstr(" (now "));
        core_buf_put_str(&line, out.old_name->len == 0u ? core_str_from_cstr("(no name)") : *out.old_name);
        core_buf_put_char(&line, ')');
    }
    groups_line(out.builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_buf_str(&line), out.end);
}

static void groups_placed(rows *builder, int32_t order) {
    char storage[GROUPS_PLACE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, storage, sizeof storage)) return;
    core_buf_put_str(&line, core_str_from_cstr("Place in the till: "));
    core_buf_put_u64(&line, order > 0 ? (uint64_t)order : 0u);
    groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_buf_str(&line), NULL);
}

static void groups_asked(view_categories_waits_out out, const items_category_info *info, const items_category_wish *wish) {
    bool added = info->kind == POS_CHANGE_ADD;
    if (added) groups_line(out.builder, VIEW_CATEGORIES_SHAPE_WAITING_ASKED, core_str_from_cstr("New group"), out.end);
    if (!added && (info->mask & POS_CATEGORY_FIELD_NAME) != 0) groups_named(out, wish->name);
    if (out.end == NULL && (info->mask & POS_CATEGORY_FIELD_ORDER) != 0) groups_placed(out.builder, wish->order);
}

static const char *view_categories_waits_state_end(uint8_t state) {
    static const char *const words[] = {
        [POS_STATE_WAITING] = NULL,
        [POS_STATE_FAILED] = "Refused by the till",
    };
    if (state == 0u || state >= sizeof words / sizeof words[0]) return "Not understood";
    return words[state];
}

static const char *groups_retry_words(bool for_end, bool added) {
    if (added) return "Ask for it again or drop it";
    return for_end ? "Ask again or ask for the old value"
                   : "Ask for the change again, or ask for the old value to leave it as it is";
}

static void groups_state(rows *builder, const items_category_info *info, view_categories_end *end) {
    bool refused = info->state == POS_STATE_FAILED;
    const char *words = end != NULL ? view_categories_waits_state_end(info->state)
                                    : (refused ? "Refused by the till" : "Not in the till yet");
    const char *action = refused ? groups_retry_words(end != NULL, info->kind == POS_CHANGE_ADD) : NULL;
    if (words != NULL) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, core_str_from_cstr(words), end);
    if (end != NULL && action != NULL) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, core_str_from_cstr(action), end);
    if (info->reason.len > 0) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, info->reason, end);
    if (end == NULL && action != NULL) groups_line(builder, VIEW_CATEGORIES_SHAPE_WAITING_NOTE, core_str_from_cstr(action), NULL);
}

static void groups_put_end(rows *builder, const items_category_info *info, const items_category_wish *wish, const core_str_t *old) {
    view_categories_end end = {0};
    groups_state(builder, info, &end);
    groups_asked((view_categories_waits_out){.builder = builder, .end = &end, .old_name = old}, info, wish);
    if (old != NULL && (end.over || end.used > VIEW_CATEGORIES_END_LIMIT)) {
        end = (view_categories_end){0};
        groups_state(builder, info, &end);
        groups_asked((view_categories_waits_out){.builder = builder, .end = &end}, info, wish);
    }
    view_categories_end_emit(builder, VIEW_CATEGORIES_PAGE_KEY_END_WORDS, &end);
}

static void groups_row(rows *builder, const items_menu *menu, uint32_t group) {
    items_category_info info;
    items_category_wish wish;
    core_str_t old_name;
    const core_str_t *old = NULL;
    if (!items_category_describe(menu, group, &info) || !items_category_wished(menu, group, &wish)) return;
    if (info.kind != POS_CHANGE_ADD && items_till_group_name(menu, group, &old_name)) old = &old_name;
    rows_begin(builder, VIEW_CATEGORIES_SHAPE_WAITING);
    view_categories_data_put_link(builder, &info);
    groups_put_end(builder, &info, &wish, old);
    groups_asked((view_categories_waits_out){.builder = builder, .old_name = old}, &info, &wish);
    groups_state(builder, &info, NULL);
}

static void groups_fill(rows *builder, const void *asked) {
    const view_categories_read *read = asked;
    size_t count = groups_waiting(read);
    size_t first = read->before < count ? read->before : count;
    size_t shown = count - first < read->rows ? count - first : read->rows;
    for (size_t index = first; index < first + shown; index++) groups_row(builder, read->menu, read->scratch->keys[index]);
    rows_rest(builder, VIEW_CATEGORIES_SHAPE_WAITING, count - first - shown);
}

bool view_categories_waiting_collect(const view_categories_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = groups_fill, .subject = read};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (place == NULL || !groups_ok(read) || read->rows == 0 || read->rows > ROWS_PAGE_ROWS) return false;
    return rows_collect(&reply, place, capacity, bytes);
}

bool view_categories_waiting_before(const view_categories_read *read, core_str_t after, uint32_t *before) {
    if (before == NULL) return false;
    *before = 0;
    if (!groups_ok(read)) return false;
    size_t count = groups_waiting(read);
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!view_categories_id_is(read->scratch->keys[index], after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}
