#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_media/src/cases_media_glue.h"

bool cases_media_of_article(const cases_media_item *item, uint32_t article) {
    return item->owner_kind == CASES_OWNER_ARTICLE && item->owner == article;
}

bool cases_media_article_room(const cases_media_book *book, const cases_media_desk *desk, uint32_t article, int64_t now_us) {
    uint32_t count = cases_media_bounded(book->count, CASES_MEDIA_ITEMS);
    uint32_t places = 0;
    uint32_t files = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_media_item *item = &book->items[index];
        if (item->owner_kind == CASES_OWNER_ARTICLE) places++;
        if (cases_media_of_article(item, article) && item->erased == 0u) files++;
    }
    for (uint32_t index = 0; index < CASES_MEDIA_UPLOADS; index++) {
        const cases_media_upload *open = &desk->uploads[index];
        if (open->owner_kind != CASES_OWNER_ARTICLE || cases_media_upload_ended(open, now_us)) continue;
        places++;
        if (open->owner == article) files++;
    }
    return places < CASES_MEDIA_ARTICLES_FILES && files < CASES_MEDIA_ARTICLE_FILES;
}
