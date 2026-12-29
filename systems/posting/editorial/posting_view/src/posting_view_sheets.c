#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

enum { LISTS = POSTING_VIEW_LIST_NOT_SENT + 1 };

static bool posting_view_skip_left(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return posting_sheets_is_left_post(post_id, ctx);
}

static bool posting_view_uses_left(uint8_t list, const posting_sheets_page *page) {
    return list == POSTING_VIEW_LIST_WAITING && page->viewer != NULL && page->viewer->goes.content != NULL;
}

static posting_view_waiting_fn posting_view_visit_of(uint8_t list) {
    static const posting_view_waiting_fn visits[LISTS] = {posting_sheets_collect_waiting, posting_sheets_collect_planned,
                                                          posting_sheets_collect_not_sent};
    return list < LISTS ? visits[list] : NULL;
}

static posting_view_skip_fn posting_view_skip_of(uint8_t list, const posting_sheets_page *page) {
    return list == POSTING_VIEW_LIST_WAITING && page->viewer != NULL ? posting_view_skip_left : NULL;
}

bool posting_view_collect_list(const posting_view_sheet_ask *ask, posting_sheets_page *page) {
    const uint8_t list = ask->list;
    uint8_t after[EDITORIAL_ID_BYTES];
    const posting_view_waiting_ask visit = {.after = posting_values_parse_hex_id(ask->item, after) ? after : NULL,
                                            .visit = posting_view_visit_of(list), .user = &page,
                                            .skip_post = posting_view_skip_of(list, page),
                                            .skip_ctx = page->viewer, .rows = ask->rows, .list = list,
                                            .with_left = posting_view_uses_left(list, page) ? 1u : 0u};
    posting_sheets_begin_page(page);
    if (visit.visit == NULL || page->place == NULL || ask->rows == 0u || ask->rows > ROWS_PAGE_ROWS) return false;
    posting_view_visit_waiting(ask->facts, ask->scratch, &visit);
    page->gone = ask->item.len > 0u && page->before == 0u;
    return page->whole;
}

bool posting_view_collect_post(const posting_view_sheet_ask *ask, posting_sheets_page *page) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_view_show_ask visit = {.post_id = post_id, .visit = posting_sheets_collect_post, .user = &page};
    posting_sheets_begin_page(page);
    page->look_room = &ask->scratch->look_room;
    if (page->place == NULL) return false;
    if (!posting_values_parse_hex_id(ask->item, post_id)) return true;
    if (!posting_view_visit_show(ask->facts, ask->scratch, &visit)) return true;
    return page->whole;
}
