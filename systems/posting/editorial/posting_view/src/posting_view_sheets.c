#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

bool posting_view_collect_waiting(const posting_view_sheet_ask *ask, posting_sheets_page *page) {
    uint8_t after[EDITORIAL_ID_BYTES];
    const bool is_number = posting_values_parse_hex_id(ask->item, after);
    const posting_view_waiting_ask visit = {.after = is_number ? after : NULL, .visit = posting_sheets_collect_waiting, .user = &page, .rows = ask->rows};
    posting_sheets_begin_page(page);
    if (page->place == NULL || ask->rows == 0u || ask->rows > ROWS_PAGE_ROWS) return false;
    posting_view_visit_waiting(ask->facts, ask->scratch, &visit);
    page->gone = ask->item.len > 0u && page->before == 0u;
    return page->whole;
}

bool posting_view_collect_post(const posting_view_sheet_ask *ask, posting_sheets_page *page) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_view_show_ask visit = {.post_id = post_id, .visit = posting_sheets_collect_post, .user = &page};
    posting_sheets_begin_page(page);
    if (page->place == NULL) return false;
    if (!posting_values_parse_hex_id(ask->item, post_id)) return true;
    if (!posting_view_visit_show(ask->facts, ask->scratch, &visit)) return true;
    return page->whole;
}
