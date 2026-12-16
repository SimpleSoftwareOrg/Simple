#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_media/cases_media_show.h"
#include "systems/house/cases/cases_media/src/cases_media_glue.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum { KILOBYTE = 1024 };

static bool in_case(const cases_media_item *item, uint32_t case_id) {
    return item->owner_kind == CASES_OWNER_CASE && item->owner == case_id && item->erased == 0u;
}

uint32_t cases_media_case_files(const cases_media_book *book, uint32_t case_id) {
    uint32_t stored = cases_media_bounded(book->count, CASES_MEDIA_ITEMS);
    uint32_t count = 0;
    for (uint32_t index = 0; index < stored; index++) count += in_case(&book->items[index], case_id) ? 1u : 0u;
    return count;
}

static void put_file(rows *builder, const cases_media_item *item, const house_roles_book *roles) {
    bool video = item->type == UPLOAD_TYPE_MP4 || item->type == UPLOAD_TYPE_WEBM || item->type == UPLOAD_TYPE_QUICKTIME;
    rows_literal(builder, "\n- file ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, item->media);
    rows_literal(builder, video ? ": video, " : ": picture, ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, item->bytes / KILOBYTE + (item->bytes % KILOBYTE != 0u ? 1u : 0u));
    rows_literal(builder, " KB, added ");
    cases_words_put_time(builder, item->stored_us);
    rows_literal(builder, " by ");
    cases_words_put_name(builder, roles, item->editor);
}

void cases_media_show_files(rows *builder, const cases_media_book *book, const house_roles_book *roles, uint32_t case_id) {
    uint32_t count = cases_media_case_files(book, case_id);
    uint32_t shown = 0;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, count == 0u ? "Files: none" : "Files:");
    for (uint32_t left = cases_media_bounded(book->count, CASES_MEDIA_ITEMS); left > 0u && shown < CASES_MEDIA_SHOW_FILES; left--) {
        if (!in_case(&book->items[left - 1u], case_id)) continue;
        put_file(builder, &book->items[left - 1u], roles);
        shown++;
    }
    if (count > shown) {
        rows_literal(builder, "\n- and older files: ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, count - shown);
    }
    rows_literal(builder, "\n");
}
