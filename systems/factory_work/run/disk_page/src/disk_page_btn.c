#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/disk_words/disk_words_lines.h"

enum { DPAGE_FIRST_TOO_LONG = 10000 };

static uint8_t dpage_level_rank(uint8_t level) {
    if (level == RUN_DISK_BELOW) return DISK_WORDS_BELOW_LIMIT;
    if (level == RUN_DISK_WARNING) return DISK_WORDS_GETTING_LOW;
    return DISK_WORDS_NO_TROUBLE;
}

static uint8_t dpage_level_tone(uint8_t level) {
    if (level == RUN_DISK_BELOW) return DISK_PAGE_TONE_ERROR;
    if (level == RUN_DISK_WARNING) return DISK_PAGE_TONE_WARNING;
    return DISK_PAGE_TONE_PLAIN;
}

static bool dpage_place_nearer(const disk_book_root *cand, const disk_book_root *best) {
    uint8_t cand_rank = dpage_level_rank(cand->level);
    uint8_t best_rank = dpage_level_rank(best->level);
    uint64_t cand_above = cand->free > cand->floor ? cand->free - cand->floor : 0u;
    uint64_t best_above = best->free > best->floor ? best->free - best->floor : 0u;
    if (cand_rank != best_rank) return cand_rank > best_rank;
    return cand_above < best_above;
}

static const disk_book_root *dpage_find_nearest(const disk_book *book) {
    const disk_book_root *best = NULL;
    for (uint8_t root = 0u; root < DISK_BOOK_ROOTS; root++) {
        const disk_book_root *cand = &book->roots[root];
        if (!disk_words_root_active(book, root) || cand->state == RUN_DISK_STATE_UNREADABLE) continue;
        if (best == NULL || dpage_place_nearer(cand, best)) best = cand;
    }
    return best;
}

static void dpage_format_free(core_buf_t *text, uint64_t bytes) {
    static const uint64_t one_gib = UINT64_C(1073741824);
    static const uint64_t one_tib = UINT64_C(1099511627776);
    static const uint64_t one_pib = UINT64_C(1125899906842624);
    uint64_t gib = bytes / one_gib;
    uint64_t tib = bytes / one_tib;
    if (gib < DPAGE_FIRST_TOO_LONG) {
        core_buf_put_u64(text, gib);
        core_buf_put_str(text, core_str_from_cstr(" GiB free"));
        return;
    }
    if (tib < DPAGE_FIRST_TOO_LONG) {
        core_buf_put_u64(text, tib);
        core_buf_put_str(text, core_str_from_cstr(" TiB free"));
        return;
    }
    core_buf_put_u64(text, bytes / one_pib);
    core_buf_put_str(text, core_str_from_cstr(" PiB free"));
}

static const disk_book_root *dpage_free_root(const disk_words_view *view) {
    if (view == NULL || view->book == NULL || view->watch != RUN_DISK_WATCH_ON) return NULL;
    return dpage_find_nearest(view->book);
}

void disk_page_free_text(core_buf_t *text, const disk_words_view *view) {
    const disk_book_root *best = dpage_free_root(view);
    if (text == NULL) return;
    core_buf_truncate(text, 0);
    if (best == NULL) return;
    if (disk_words_trouble(best) == DISK_WORDS_BELOW_LIMIT) core_buf_put_str(text, core_str_from_cstr("Low space: "));
    if (disk_words_trouble(best) == DISK_WORDS_GETTING_LOW) core_buf_put_str(text, core_str_from_cstr("Getting low: "));
    dpage_format_free(text, best->free);
}

uint8_t disk_page_free(core_buf_t *text, const disk_words_view *view) {
    const disk_book_root *best = dpage_free_root(view);
    disk_page_free_text(text, view);
    return text == NULL || best == NULL ? DISK_PAGE_TONE_NONE : dpage_level_tone(best->level);
}
