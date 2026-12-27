#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include "apps/club/face/face_collect_posts.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

typedef struct press_ask_taker {
    press_ask_sheet *sheet;
} press_ask_taker;

const char press_ask_too_long[] = "This post is longer than the page shows whole.";
const char press_ask_unseen[] = "This post holds signs nobody can see. Look at it with Claude first.";

static const char PRESS_ASK_NOT_HERE[] = "This post is not here.";
static const char PRESS_ASK_NOT_WAITING[] = "This post is not waiting for a yes.";
static const char PRESS_ASK_REFUSED_BEFORE[] = "A channel refused this post before. Look at it with Claude first.";
static const char PRESS_ASK_NOT_WHOLE[] = "This post could not be read whole here. Look at it with Claude.";
static const char PRESS_ASK_TWO_TEXTS[] = "There are two texts for this post. Choose one with Claude first.";
static const char PRESS_ASK_OLDER[] = "This page was drawn from an older text. Load it again.";

static void press_ask_take(const posting_page_show_source *source, const void *user) {
    const press_ask_taker *taker = user;
    press_ask_sheet *sheet = taker->sheet;
    posting_page_build_show(source->input, source->sheet, source->room, &sheet->show);
    sheet->rows = (core_str_t){.ptr = source->sheet->data, .len = source->sheet->used};
    sheet->overflow = source->sheet->overflow;
    sheet->text = sheet->show.text;
}

static bool press_ask_take_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const press_ask_taker taker = {.sheet = sheet};
    const posting_view_show_ask ask = {.post_id = post_id, .visit = press_ask_take, .user = &taker};
    if (!posting_fields_parse_hex(press->thing, post_id, sizeof post_id)) return false;
    sheet->entry = posts_find(facts->posts, post_id);
    return sheet->entry != NULL && posting_view_visit_show(facts, sheet->room, &ask);
}

static const char *press_ask_post_words(const posting_view_facts *facts, press_ask_sheet *sheet) {
    const uint32_t passing = (uint32_t)POSTING_COLUMNS_UNREAD_PRICES | (uint32_t)POSTING_COLUMNS_UNREAD_DAY;
    if (sheet->show.item.can_approve != 1u) return PRESS_ASK_NOT_WAITING;
    if (face_posts_refused(facts, sheet->entry->post_id)) return PRESS_ASK_REFUSED_BEFORE;
    if ((sheet->show.unread & ~passing) != 0u || sheet->overflow) return PRESS_ASK_NOT_WHOLE;
    if (!posting_content_approval_of(facts->content, sheet->entry->post_id, &sheet->found)) return PRESS_ASK_NOT_WHOLE;
    return NULL;
}

static bool press_ask_is_clean(press_ask_sheet *sheet, core_str_t piece, bool keep_lines) {
    const core_str_t cleaned = press_ask_clean_text(piece, sheet->line, sizeof sheet->line, keep_lines);
    return core_str_eq(cleaned, piece);
}

static bool press_ask_are_rows_clean(press_ask_sheet *sheet) {
    size_t place = 0;
    core_str_t row;
    while (press_ask_next_row(sheet->rows, &place, &row)) {
        if (!press_ask_is_left_out(row) && !press_ask_is_clean(sheet, row, false)) return false;
    }
    return true;
}

static bool press_ask_is_all_seen(press_ask_sheet *sheet) {
    core_str_t value;
    if (press_ask_find_row(sheet->rows, "unseen: ", &value)) return false;
    return press_ask_is_clean(sheet, sheet->text, true) && press_ask_are_rows_clean(sheet);
}

static bool press_ask_is_seen(const pageserve_press *press, press_ask_sheet *sheet) {
    if (sheet->show.hash.len != POSTING_COLUMNS_HASH_MAX_BYTES || !core_str_eq(sheet->show.hash, press->seen)) return false;
    return posting_fields_parse_hex(sheet->show.hash, sheet->shown, sizeof sheet->shown);
}

static const char *press_ask_text_words(const pageserve_press *press, press_ask_sheet *sheet) {
    core_str_t value;
    if (sheet->text.len > POSTING_COLUMNS_TEXT_MAX_BYTES) return press_ask_too_long;
    if (!press_ask_is_all_seen(sheet)) return press_ask_unseen;
    if (press_ask_find_row(sheet->rows, "choose: ", &value)) return PRESS_ASK_TWO_TEXTS;
    return press_ask_is_seen(press, sheet) ? NULL : PRESS_ASK_OLDER;
}

const char *press_ask_judge_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet) {
    const char *words = press_ask_post_words(facts, sheet);
    return words != NULL ? words : press_ask_text_words(press, sheet);
}

const char *press_ask_read_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet) {
    if (!press_ask_take_sheet(facts, press, sheet)) return PRESS_ASK_NOT_HERE;
    return press_ask_judge_sheet(facts, press, sheet);
}
