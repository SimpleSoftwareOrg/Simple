#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

enum { KNOWHOW_COLUMNS_TAGS_ROOM = 248, KNOWHOW_COLUMNS_WHOM_ROOM = 64 };

static bool knowhow_columns_add_tag(core_buf_t *buffer, core_str_t tag) {
    size_t gap = core_buf_len(buffer) > 0u ? 2u : 0u;
    if (tag.len == 0u) return true;
    if (tag.len > KNOWHOW_COLUMNS_TAGS_SHOWN || core_buf_len(buffer) + gap > KNOWHOW_COLUMNS_TAGS_SHOWN - tag.len) return false;
    if (gap > 0u) core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_str(buffer, tag);
    return true;
}

void knowhow_columns_put_tags(rows *builder, core_str_t tags) {
    char storage[KNOWHOW_COLUMNS_TAGS_ROOM];
    core_buf_t buffer;
    size_t start = 0;
    bool cut = false;
    if (tags.len == 0u || !core_buf_init(&buffer, storage, sizeof storage)) return;
    for (size_t place = 0; place <= tags.len; place++) {
        if (place < tags.len && tags.ptr[place] != ',') continue;
        if (!knowhow_columns_add_tag(&buffer, (core_str_t){tags.ptr + start, place - start})) {
            cut = true;
            break;
        }
        start = place + 1u;
    }
    if (cut) core_buf_put_str(&buffer, core_str_from_cstr(" ..."));
    if (core_buf_len(&buffer) > 0u) rows_text_masked(builder, KNOWHOW_COLUMNS_KEY_TAGS, core_buf_str(&buffer), ROWS_MASK_SPACE);
}

static void knowhow_columns_add_whom(core_buf_t *buffer, const char *word) {
    if (core_buf_len(buffer) > 0u) core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_str(buffer, core_str_from_cstr(word));
}

static void knowhow_columns_put_check(rows *builder, const knowhow_columns_article *article) {
    if (article->stale != 0u) {
        knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_CHECK, KNOWHOW_COLUMNS_KEY_CHECK_WORDS,
                                  KNOWHOW_COLUMNS_STATE_NOT_CHECKED);
        return;
    }
    if (article->checked != 0u) {
        knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_CHECK, KNOWHOW_COLUMNS_KEY_CHECK_WORDS,
                                  KNOWHOW_COLUMNS_STATE_CHECKED);
    }
}

static void knowhow_columns_put_read(rows *builder, const knowhow_columns_article *article) {
    if (article->asked == 0u) return;
    knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_READ, KNOWHOW_COLUMNS_KEY_READ_WORDS,
                              article->read != 0u ? KNOWHOW_COLUMNS_STATE_READ : KNOWHOW_COLUMNS_STATE_MUST_READ);
}

static void knowhow_columns_name_whom(core_buf_t *buffer, const knowhow_columns_article *article) {
    if (article->everyone != 0u) knowhow_columns_add_whom(buffer, "everyone");
    if (article->you != 0u) knowhow_columns_add_whom(buffer, "you");
    if (article->bar != 0u) knowhow_columns_add_whom(buffer, "the bar");
    if (article->door != 0u) knowhow_columns_add_whom(buffer, "the door");
    if (article->positions != 0u) knowhow_columns_add_whom(buffer, "some positions");
}

static void knowhow_columns_put_whom(rows *builder, const knowhow_columns_article *article) {
    char storage[KNOWHOW_COLUMNS_WHOM_ROOM];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, sizeof storage)) return;
    knowhow_columns_name_whom(&buffer, article);
    if (core_buf_len(&buffer) > 0u) rows_text(builder, KNOWHOW_COLUMNS_KEY_FOR_WHOM, core_buf_str(&buffer));
}

void knowhow_columns_put_article_cells(rows *builder, const knowhow_columns_article *article) {
    uint32_t access = 0;
    if (builder == NULL || article == NULL) return;
    access = article->owners_only != 0u ? KNOWHOW_COLUMNS_STATE_OWNERS_ONLY : KNOWHOW_COLUMNS_STATE_STAFF;
    knowhow_columns_put_head(builder, article->article, article->has_text != 0u, article->title);
    if (article->has_text != 0u) knowhow_columns_put_tags(builder, article->tags);
    knowhow_columns_put_state(builder, KNOWHOW_COLUMNS_KEY_ACCESS, KNOWHOW_COLUMNS_KEY_ACCESS_WORDS, access);
    rows_signed(builder, KNOWHOW_COLUMNS_KEY_CHANGED, article->changed_day);
    knowhow_columns_put_by(builder, article->editor_name, article->editor);
    rows_unsigned(builder, KNOWHOW_COLUMNS_KEY_VERSION, article->version);
    knowhow_columns_put_check(builder, article);
    knowhow_columns_put_read(builder, article);
    knowhow_columns_put_whom(builder, article);
}

void knowhow_columns_put_article(rows *builder, const knowhow_columns_article *article) {
    if (builder == NULL || article == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_ARTICLE);
    knowhow_columns_put_article_cells(builder, article);
}
