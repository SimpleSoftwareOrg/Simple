#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include "apps/club/face/face_collect_posts.h"

const char press_ask_too_long[] = "This post is longer than the page shows whole.";
const char press_ask_unseen[] = "This post holds signs nobody can see. Look at it with Claude first.";

static const char PRESS_ASK_NOT_HERE[] = "This post is not here.";
static const char PRESS_ASK_CANNOT[] = "This post cannot be approved as it is now. Load the page again.";
static const char PRESS_ASK_REFUSED_BEFORE[] = "A channel refused this post before. Look at it with Claude first.";
static const char PRESS_ASK_NOT_WHOLE[] = "This post could not be read whole here. Look at it with Claude.";
static const char PRESS_ASK_HAND_AND_TEST[] = "This channel is worked by hand and still marked for the TEST bot. Settle that with Claude first.";
static const char PRESS_ASK_TWO_TEXTS[] = "There are two texts for this post. Choose one with Claude first.";
static const char PRESS_ASK_OLDER[] = "This page was drawn from an older text. Load it again.";

static const char *press_ask_cannot_words(core_str_t rows) {
    const char *online = press_ask_online_words(rows);
    return online != NULL ? online : PRESS_ASK_CANNOT;
}

static const char *press_ask_post_words(const posting_view_facts *facts, press_ask_sheet *sheet) {
    const posting_view_question_post *question = &sheet->question;
    if (!question->can_approve) return press_ask_cannot_words(question->rows);
    if (face_posts_refused(facts, question->post_id)) return PRESS_ASK_REFUSED_BEFORE;
    if (!question->is_whole) return PRESS_ASK_NOT_WHOLE;
    if (!posting_content_approval_of(facts->content, question->post_id, &sheet->found)) return PRESS_ASK_NOT_WHOLE;
    if (sheet->found.route.is_test != 0u && press_ask_bot_of(facts, sheet) == PRESS_ASK_BY_HAND) return PRESS_ASK_HAND_AND_TEST;
    return NULL;
}

static bool press_ask_is_clean(press_ask_sheet *sheet, core_str_t piece, bool keep_lines) {
    const core_str_t cleaned = press_ask_clean_text(piece, sheet->line, sizeof sheet->line, keep_lines);
    return core_str_eq(cleaned, piece);
}

static bool press_ask_are_rows_clean(press_ask_sheet *sheet) {
    size_t place = 0;
    core_str_t row;
    while (press_ask_next_row(sheet->question.rows, &place, &row)) {
        if (!press_ask_is_left_out(row) && !press_ask_is_clean(sheet, row, false)) return false;
    }
    return true;
}

static bool press_ask_is_all_seen(press_ask_sheet *sheet) {
    core_str_t value;
    if (press_ask_find_row(sheet->question.rows, "unseen: ", &value)) return false;
    return press_ask_is_clean(sheet, sheet->question.text, true) && press_ask_are_rows_clean(sheet);
}

static const size_t PRESS_ASK_HEX_PER_BYTE = 2u;

static bool press_ask_is_seen(const pageserve_press *press, const press_ask_sheet *sheet) {
    const core_str_t hash = sheet->question.shown_hex;
    return hash.len == (size_t)EDITORIAL_HASH_BYTES * PRESS_ASK_HEX_PER_BYTE && core_str_eq(hash, press->seen);
}

static const char *press_ask_text_words(const pageserve_press *press, press_ask_sheet *sheet) {
    core_str_t value;
    const char *words;
    if (sheet->question.text.len > POSTING_VIEW_QUESTION_TEXT_MAX) return press_ask_too_long;
    if (!press_ask_is_all_seen(sheet)) return press_ask_unseen;
    if (press_ask_find_row(sheet->question.rows, "choose: ", &value)) return PRESS_ASK_TWO_TEXTS;
    words = press_ask_step_words(sheet->question.rows);
    if (words != NULL) return words;
    return press_ask_is_seen(press, sheet) ? NULL : PRESS_ASK_OLDER;
}

const char *press_ask_judge_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet) {
    const char *words = press_ask_post_words(facts, sheet);
    return words != NULL ? words : press_ask_text_words(press, sheet);
}

const char *press_ask_read_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet) {
    if (!posting_view_question_of(facts, sheet->room, press->thing, &sheet->question)) return PRESS_ASK_NOT_HERE;
    return press_ask_judge_sheet(facts, press, sheet);
}
